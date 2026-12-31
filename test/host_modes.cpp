// The PPP, SLIP and LocalTalk modes (zhostnet, zpppmode, zslipmode, zlocaltalkmode) on the build machine,
// against a small fake of the Arduino core and lwIP: scripts/test-host.sh.
//
//   host_modes          the checks
//   host_modes PORT [ADDRESS]
//                       a modem on a TCP port, for an emulated computer:
//                       AT commands get OK, ATDT5517546 is PPP, ATDT5517545
//                       SLIP; every ping sent through it is answered.
//                       AT+LOCALTALK's packets are real ones, but only on
//                       this machine (the loopback interface); with ADDRESS
//                       (127.0.0.2, ...) it has that one, and finds a router
//                       that needs no group (dvi-feather-terminal's tools/router)
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>
typedef std::vector<uint8_t> bytes;

// ---- lwIP
typedef int8_t err_t;
typedef uint8_t u8_t;
#define ERR_OK 0
#define ERR_IF (-12)
#define IP_PROTO_ICMP 1
#define IP_PROTO_UDP 17
#define IP_PROTO_TCP 6
enum { PBUF_RAW, PBUF_IP };
enum { PBUF_RAM };
struct pbuf { pbuf *next; void *payload; uint16_t tot_len, len; int ref; };
struct ip4_addr_t { uint8_t b[4]; };
typedef ip4_addr_t ip_addr_t;
#define IP4_ADDR(a, x, y, z, w) ((a)->b[0] = (x), (a)->b[1] = (y), (a)->b[2] = (z), (a)->b[3] = (w))
struct netif;
typedef err_t (*netif_input_fn)(pbuf *p, netif *inp);
typedef err_t (*netif_output_fn)(netif *n, pbuf *p, const ip4_addr_t *ip);
struct netif { netif *next; char name[2]; netif_input_fn input; netif_output_fn output; };
static netif *netif_list, *netif_default;
static int pbufs;

static pbuf *pbuf_alloc(int, uint16_t len, int)
{
  pbuf *p = new pbuf{NULL, malloc(len ? len : 1), len, len, 1};
  ++pbufs;
  return p;
}
static void pbuf_free(pbuf *p)
{
  while(p != NULL && --p->ref == 0)
  {
    pbuf *next = p->next;
    free(p->payload);
    delete p;
    --pbufs;
    p = next;
  }
}
static uint16_t pbuf_copy_partial(const pbuf *p, void *to, uint16_t len, uint16_t offset)
{
  uint16_t n = 0;
  for(; p != NULL && n < len; p = p->next)
  {
    if(offset >= p->len) { offset -= p->len; continue; }
    uint16_t k = p->len - offset;
    if(k > len - n) k = len - n;
    memcpy((uint8_t *)to + n, (uint8_t *)p->payload + offset, k);
    n += k;
    offset = 0;
  }
  return n;
}
struct raw_pcb;
typedef u8_t (*raw_recv_fn)(void *arg, raw_pcb *pcb, pbuf *p, const ip_addr_t *addr);
struct raw_pcb { raw_pcb *next; uint8_t protocol; raw_recv_fn recv; void *arg; };
static raw_pcb *raws;
static raw_pcb *raw_new(uint8_t proto) { return raws = new raw_pcb{raws, proto, NULL, NULL}; }
static void raw_recv(raw_pcb *r, raw_recv_fn fn, void *arg) { r->recv = fn; r->arg = arg; }
static void raw_remove(raw_pcb *r)
{
  raw_pcb **p = &raws;
  while(*p != r) p = &(*p)->next;
  *p = r->next;
  delete r;
}

// ---- the Arduino core and the rest of Zimodem
struct IPAddress
{
  uint8_t b[4];
  IPAddress(uint8_t x, uint8_t y, uint8_t z, uint8_t w) : b{x, y, z, w} {}
  IPAddress(uint32_t a) { memcpy(b, &a, 4); }
  IPAddress(const ip_addr_t &a) { memcpy(b, a.b, 4); }
  uint8_t operator[](int i) const { return b[i]; }
  operator uint32_t() const { uint32_t a; memcpy(&a, b, 4); return a; }
};
#define WL_CONNECTED 3
static uint8_t own_mac[6] = {2, 0, 0xc0, 0xff, 0xee, 1};
static struct
{
  IPAddress ip;
  int state;
  IPAddress localIP() { return ip; }
  int status() { return state; }
  void setSleep(bool) {}
  void macAddress(uint8_t *mac) { memcpy(mac, own_mac, 6); }
} WiFi = {IPAddress(192, 168, 1, 50), WL_CONNECTED};
[[maybe_unused]] static struct { unsigned heap; unsigned getFreeHeap() { return heap; } } ESP = {20000};
static bool in_callback;
static void yield() { if(in_callback) { puts("yield in the stack's callback: a panic"); abort(); } }
static void delay(int) {}
static unsigned long now_ms;
static unsigned long millis() { return now_ms; }
static struct
{
  std::deque<uint8_t> in;
  int available() { return in.size(); }
  int read() { int c = in.front(); in.pop_front(); return c; }
} HWSerial;
#define SER_WRITE_BUFSIZE 4096
static bytes sent; // to the host computer
static int room = SER_WRITE_BUFSIZE - 1;
static int serialOutBufferBytesRemaining() { return room; }
static void serialOutDeque() {}
enum FlowControlType { FCT_DISABLED, FCT_RTSCTS };
struct ZSerial
{
  void setFlowControlType(FlowControlType) {}
  void setPetsciiMode(bool) {}
  void setXON(bool) {}
  bool isSerialOut() { return true; }
  void printb(uint8_t c)
  {
    if(in_callback) { puts("the serial port in the stack's callback"); abort(); }
    sent.push_back(c);
  }
};
struct ZMode { virtual void serialIncoming() {} virtual void loop() {} };
struct ZCommand : ZMode { FlowControlType getFlowControlType() { return FCT_DISABLED; } } commandMode;
static ZMode *currMode = &commandMode;
enum HangupType { HANGUP_NONE, HANGUP_DTR };
static struct { HangupType type; HangupType getHangupType() { return type; } } streamMode = {HANGUP_DTR};
static bool pinSupport[32];
static int pinDTR = 12, dtrActive = 0, dtrInactive = 1, dtr;
static int digitalRead(int) { return dtr; }
static bool logFileOpen = false;
static void logSerialIn(uint8_t) {}
static void logPrintln(const char *) {}
static void logFileLoop() {}
template<typename... T> static void logPrintf(const char *, T...) {}
template<typename... T> static void debugPrintf(const char *, T...) {}

// WiFiUDP on the multicast group: from and to the checks, or a socket's.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static std::deque<bytes> udp_in, udp_out, relay_in;
static std::deque<bytes> direct_out; // to a router's port, after the address it went to
static IPAddress relay_from(10, 0, 0, 1);
static int udp_socket = -1, direct_socket = -1; // the latter is bound to an address of our own
static bool udp_joined;
#ifndef ZIMODEM_ESP32
struct udp_pcb;
typedef uint16_t u16_t;
typedef void (*udp_recv_fn)(void *arg, udp_pcb *pcb, pbuf *p, const ip_addr_t *addr, u16_t port);
struct udp_pcb { udp_pcb *next; uint16_t local_port; udp_recv_fn recv; void *arg; };
static udp_pcb *udp_pcbs;
static void udp_recv(udp_pcb *u, udp_recv_fn fn, void *arg) { u->recv = fn; u->arg = arg; }
static void udp_open_pcb(uint16_t port) { udp_pcbs = new udp_pcb{udp_pcbs, port, NULL, NULL}; }
static void udp_close_pcb(uint16_t port)
{
  for(udp_pcb **p = &udp_pcbs; *p != NULL; p = &(*p)->next)
    if((*p)->local_port == port) { udp_pcb *u = *p; *p = u->next; delete u; return; }
}
#else
static void udp_open_pcb(uint16_t) {}
static void udp_close_pcb(uint16_t) {}
#endif
struct WiFiUDP
{
  bytes out, in;
  bool relay = false;
  IPAddress to = IPAddress(0u), from = IPAddress(0u); // to: 0 is the group
  IPAddress remoteIP() { return from; }
  int beginPacket(IPAddress ip, uint16_t port) { out.clear(); to = ip; return port == 1956; }
  uint8_t begin(uint16_t port) { relay = port == 1955; if(relay) udp_open_pcb(port); return relay; }
  uint8_t beginMulticast(IPAddress g, uint16_t port)
  {
    udp_joined = g[0] == 239 && g[1] == 192 && g[2] == 76 && g[3] == 84 && port == 1954;
    if(udp_joined) udp_open_pcb(port);
    return udp_joined;
  }
  uint8_t beginMulticast(IPAddress, IPAddress g, uint16_t port) { return beginMulticast(g, port); }
  int beginMulticastPacket() { out.clear(); to = IPAddress(0u); return 1; }
  int beginPacketMulticast(IPAddress, uint16_t, IPAddress) { return beginMulticastPacket(); }
  size_t write(const uint8_t *d, size_t n) { out.insert(out.end(), d, d + n); return n; }
  int endPacket()
  {
    if((uint32_t)to != 0)
    {
      if(direct_socket < 0) { out.insert(out.begin(), to.b, to.b + 4); direct_out.push_back(out); return 1; }
      sockaddr_in a = {};
      a.sin_family = AF_INET;
      a.sin_port = htons(1956);
      // a broadcast: only on this machine
      a.sin_addr.s_addr = (uint32_t)to == 0xffffffffu ? htonl(INADDR_LOOPBACK) : (uint32_t)to;
      return sendto(direct_socket, out.data(), out.size(), 0, (sockaddr *)&a, sizeof a) >= 0;
    }
    if(udp_socket < 0) { udp_out.push_back(out); return 1; }
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(1954);
    a.sin_addr.s_addr = inet_addr("239.192.76.84");
    return sendto(udp_socket, out.data(), out.size(), 0, (sockaddr *)&a, sizeof a) >= 0;
  }
  int parsePacket()
  {
#ifdef ZIMODEM_ESP32
    if(!in.empty()) return 0; // as the core's: the last one is not read
#endif
    if(relay)
    {
      from = relay_from;
      if(direct_socket >= 0)
      {
        uint8_t b[1460];
        sockaddr_in a;
        socklen_t size = sizeof a;
        ssize_t n = recvfrom(direct_socket, b, sizeof b, MSG_DONTWAIT, (sockaddr *)&a, &size);
        if(n <= 0) return 0;
        from = IPAddress((uint32_t)a.sin_addr.s_addr);
        in.assign(b, b + n);
        return n;
      }
      if(relay_in.empty()) return 0;
      in = relay_in.front();
      relay_in.pop_front();
      return in.size();
    }
    if(udp_socket >= 0)
    {
      uint8_t b[1460];
      ssize_t n = recv(udp_socket, b, sizeof b, MSG_DONTWAIT);
      if(n > 0) udp_in.push_back(bytes(b, b + n));
    }
    if(udp_in.empty()) return 0;
    in = udp_in.front();
    udp_in.pop_front();
    return in.size();
  }
  int available() { return in.size(); }
  int read() { int c = in[0]; in.erase(in.begin()); return c; }
  int read(uint8_t *d, size_t n) { memcpy(d, in.data(), n); in.erase(in.begin(), in.begin() + n); return n; }
  void stop() { if(!relay) udp_joined = false; udp_close_pcb(relay ? 1955 : 1954); in.clear(); }
};

#ifdef ZIMODEM_ESP32
// AsyncUDP: deliver() is its task.
#include <functional>
typedef int *SemaphoreHandle_t;
#define portMAX_DELAY 0
static int locked;
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &locked; }
static void xSemaphoreTake(SemaphoreHandle_t, int) { if(locked++) { puts("locked twice"); abort(); } }
static void xSemaphoreGive(SemaphoreHandle_t) { --locked; }
struct AsyncUDPPacket { bytes b; IPAddress from; IPAddress remoteIP() { return from; } uint8_t *data() { return b.data(); } size_t length() { return b.size(); } };
struct AsyncUDP
{
  std::function<void(AsyncUDPPacket &)> handler;
  WiFiUDP s;
  void onPacket(std::function<void(AsyncUDPPacket &)> h) { handler = h; }
  bool listenMulticast(IPAddress g, uint16_t port) { return s.beginMulticast(g, port); }
  bool listen(uint16_t port) { return s.begin(port); }
  void close() { s.stop(); }
  size_t writeTo(const uint8_t *d, size_t n, IPAddress ip, uint16_t port)
  {
    if(port == 1954) s.beginMulticastPacket();
    else s.beginPacket(ip, port);
    s.out.assign(d, d + n);
    return s.endPacket() ? n : 0;
  }
  void deliver()
  {
    for(s.in.clear(); s.parsePacket() > 0; s.in.clear())
    {
      AsyncUDPPacket p = {s.in, s.from};
      in_callback = true; // no serial port, no yield()
      handler(p);
      in_callback = false;
    }
  }
};
#endif

#define INCLUDE_SLIP true
#define INCLUDE_PPP true
#define INCLUDE_LOCALTALK true
static ZSerial sserial;
#include "../zimodem/zhostnet.h"
#include "../zimodem/zslipmode.h"
#include "../zimodem/zpppmode.h"
#define private public // deliver()
#include "../zimodem/zlocaltalkmode.h"
#undef private
static ZSLIPMode slipMode;
static ZPPPMode pppMode;
static ZLocalTalkMode localTalkMode;
#include "../zimodem/zhostnet.ino"
#include "../zimodem/zslipmode.ino"
#include "../zimodem/zpppmode.ino"
#include "../zimodem/zlocaltalkmode.ino"

// ---- the network
static netif wifi;
static std::vector<bytes> transmitted;   // from the host computer
static int own;                          // packets left to the modem's stack

static err_t driver_output(netif *, pbuf *p, const ip4_addr_t *)
{
  transmitted.push_back(bytes((uint8_t *)p->payload, (uint8_t *)p->payload + p->len));
  return ERR_OK; // the reference it holds meanwhile is given back
}
static err_t stack_input(pbuf *p, netif *) { ++own; pbuf_free(p); return ERR_OK; }

// A packet from the network, in two pbufs, a short frame with its padding.
static void receive(const bytes &ip)
{
  bytes frame(14, 0);
  frame.insert(frame.end(), ip.begin(), ip.end());
  size_t skip = 0;
#ifdef ZIMODEM_ESP32
  if(frame.size() < 60) frame.resize(60);
#else
  skip = 14; // where ip4_input() has got to, the padding cut off
#endif
  size_t n = frame.size() - skip, half = n / 2;
  pbuf *p = pbuf_alloc(PBUF_RAW, half, PBUF_RAM), *q = pbuf_alloc(PBUF_RAW, n - half, PBUF_RAM);
  memcpy(p->payload, &frame[skip], half);
  memcpy(q->payload, &frame[skip + half], n - half);
  p->next = q;
  p->tot_len = n;
  in_callback = true;
#ifdef ZIMODEM_ESP32
  wifi.input(p, &wifi);
#else
  bool eaten = false;
  for(raw_pcb *r = raws; r != NULL && !eaten; r = r->next)
    eaten = r->protocol == ip[9] && r->recv(r->arg, r, p, NULL);
  if(!eaten) stack_input(p, &wifi);
#endif
  in_callback = false;
}

static bytes packet(uint8_t proto, const uint8_t *src, const uint8_t *dst, const bytes &data)
{
  bytes p = {0x45, 0, 0, 0, 0, 1, 0, 0, 64, proto, 0, 0};
  p.insert(p.end(), src, src + 4);
  p.insert(p.end(), dst, dst + 4);
  p.insert(p.end(), data.begin(), data.end());
  p[2] = p.size() >> 8;
  p[3] = p.size();
  return p;
}
static uint16_t sum(const uint8_t *p, size_t n)
{
  uint32_t t = 0;
  for(size_t i = 0; i < n; i++) t += (i & 1) ? p[i] : p[i] << 8;
  while(t >> 16) t = (t & 0xffff) + (t >> 16);
  return ~t;
}

static void host(const bytes &b)
{
  HWSerial.in.insert(HWSerial.in.end(), b.begin(), b.end());
  while(HWSerial.available() && currMode != &commandMode) currMode->serialIncoming();
}

// ---- PPP's framing, written apart from the modem's
static bytes ppp(uint16_t proto, const bytes &data)
{
  bytes f = {0xff, 0x03, (uint8_t)(proto >> 8), (uint8_t)proto};
  f.insert(f.end(), data.begin(), data.end());
  uint16_t fcs = 0xffff;
  for(uint8_t b : f)
  {
    fcs ^= b;
    for(int i = 0; i < 8; i++) fcs = (fcs & 1) ? (fcs >> 1) ^ 0x8408 : fcs >> 1;
  }
  fcs = ~fcs;
  f.push_back(fcs);
  f.push_back(fcs >> 8);
  bytes out = {0x7e};
  for(uint8_t b : f)
  {
    if(b < 0x20 || b == 0x7d || b == 0x7e) { out.push_back(0x7d); b ^= 0x20; }
    out.push_back(b);
  }
  out.push_back(0x7e);
  return out;
}
static bytes control(uint16_t proto, uint8_t code, uint8_t id, bytes data)
{
  bytes d = {code, id, (uint8_t)((data.size() + 4) >> 8), (uint8_t)(data.size() + 4)};
  d.insert(d.end(), data.begin(), data.end());
  return ppp(proto, d);
}

#define CHECK(x) do { if(!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); ++failures; } } while(0)
static int failures;
// What the host computer has got since the last time is just these.
static void check_sent(int line, const std::vector<bytes> &frames)
{
  bytes want;
  for(const bytes &f : frames) want.insert(want.end(), f.begin(), f.end());
  if(want != sent)
  {
    printf("FAILED line %d: sent", line);
    for(uint8_t b : sent) printf(" %02x", b);
    printf("\n  not");
    for(uint8_t b : want) printf(" %02x", b);
    puts("");
    ++failures;
  }
  sent.clear();
}
#define SENT(...) check_sent(__LINE__, {__VA_ARGS__})
#define LCP 0xc021
#define IPCP 0x8021
static const bytes address = {3, 6, 192, 168, 1, 50};
static const uint8_t modem_ip[4] = {192, 168, 1, 50}, far_ip[4] = {8, 8, 8, 8};

static void connect()
{
  pppMode.switchTo();
  sent.clear();
  host(control(LCP, 1, 1, {}));
  host(control(LCP, 2, 1, {}));
  host(control(IPCP, 1, 2, address));
  sent.clear();
}

static void test_negotiation()
{
  pppMode.switchTo();
  // MacPPP 2.1.3's own first requests
  const bytes lcp = {2, 6, 0, 0, 0, 0, 5, 6, 0, 0, 0, 42, 7, 2, 8, 2};
  host(control(LCP, 1, 1, lcp));
  SENT(control(LCP, 2, 1, lcp), control(LCP, 1, 1, {}));
  host(control(LCP, 1, 2, lcp)); // again, as ours was not there yet
  SENT(control(LCP, 2, 2, lcp));
  host(control(LCP, 2, 1, {}));
  host(control(IPCP, 1, 5, {2, 6, 0, 0x2d, 0x0f, 1, 3, 6, 0, 0, 0, 0}));
  SENT(control(IPCP, 4, 5, {2, 6, 0, 0x2d, 0x0f, 1})); // no header compression
  host(control(IPCP, 1, 6, {3, 6, 0, 0, 0, 0}));
  SENT(control(IPCP, 3, 6, address)); // this is your address
  host(control(IPCP, 1, 7, address));
  SENT(control(IPCP, 2, 7, address), control(IPCP, 1, 1, address));
  host(control(IPCP, 3, 1, {3, 6, 10, 0, 0, 1}));
  SENT(control(IPCP, 1, 2, {}));
  host(control(LCP, 9, 8, {0, 0, 0, 42, 'h', 'i'}));
  SENT(control(LCP, 10, 8, {0, 0, 0, 0, 'h', 'i'}));
  host(ppp(0x80fd, {1, 1, 0, 4}));
  SENT(control(LCP, 8, 2, {0x80, 0xfd, 1, 1, 0, 4}));
  // The host started anew: from the beginning
  host(control(LCP, 1, 1, {3, 4, 0xc0, 0x23}));
  SENT(control(LCP, 4, 1, {3, 4, 0xc0, 0x23})); // no passwords
  host(control(LCP, 1, 2, {}));
  SENT(control(LCP, 2, 2, {}), control(LCP, 1, 3, {}));
  // Malformed ones: no answer, and no harm
  host(control(LCP, 1, 9, {5, 0, 1, 2}));
  host(control(LCP, 1, 9, {5, 1}));
  host(control(LCP, 1, 9, {5, 60, 1}));
  host(control(LCP, 1, 9, {5}));
  host(control(LCP, 1, 9, bytes(300, 2)));
  host(ppp(LCP, {1, 9, 0, 200}));
  host(ppp(LCP, {1, 9, 0, 0}));
  host(ppp(LCP, {1}));
  host({0x7e, 0xff, 0x7e, 0x7d, 0x7e});
  SENT();
  // Hung up: what follows is for command mode
  host(control(LCP, 5, 7, {}));
  SENT(control(LCP, 6, 7, {}));
  CHECK(currMode == &commandMode);
}

static void test_packets()
{
  connect();
  const bytes out = packet(6, modem_ip, far_ip, bytes(1400, 0x7e));
  for(int i = 0; i < 20; i++) host(ppp(0x21, out));
  CHECK(transmitted.size() == 20 && transmitted[19] == out);
  transmitted.clear();
  CHECK(pbufs == 0);

  const bytes in = packet(6, far_ip, modem_ip, {1, 2, 3}), big = packet(17, far_ip, modem_ip, bytes(1480, 0x7d));
  receive(in);
  receive(big);
  SENT(); // not from the callback
  pppMode.loop();
  SENT(ppp(0x21, in));
  room = 100;
  pppMode.loop();
  SENT(); // no room yet
  room = SER_WRITE_BUFSIZE - 1;
  pppMode.loop();
  SENT(ppp(0x21, big));
  pppMode.loop();
  SENT();

  // The modem's own: its dhcp lease, others' addresses
  own = 0;
  const uint8_t all[4] = {192, 168, 1, 255};
  receive(packet(17, far_ip, modem_ip, {0, 67, 0, 68, 0, 8, 0, 0}));
  receive(packet(17, far_ip, all, {0, 1, 0, 2, 0, 8, 0, 0}));
  CHECK(own == 2);
  // More than the queue has room for, and no memory: dropped
  for(int i = 0; i < 20; i++) receive(in);
  int got = 0;
  for(int i = 0; i < 20; i++) { pppMode.loop(); got += !sent.empty(); sent.clear(); }
  CHECK(got == HOSTNET_QUEUE - 1);
#ifndef ZIMODEM_ESP32
  ESP.heap = 5000;
  receive(in);
  ESP.heap = 20000;
  pppMode.loop();
  SENT();
#endif
  // DTR, and the packets still queued
  receive(in);
  dtr = dtrInactive;
  streamMode.type = HANGUP_NONE;
  pppMode.loop();
  CHECK(currMode == &pppMode);
  dtr = dtrActive;
  streamMode.type = HANGUP_DTR;
  pppMode.loop();
  receive(in);
  dtr = dtrInactive;
  pppMode.loop();
  CHECK(currMode == &commandMode && raws == NULL && wifi.input == stack_input);
  dtr = dtrActive;
  CHECK(pbufs == 0);
  own = 0;
  receive(in);
  CHECK(own == 1); // the modem's own again
  sent.clear();
}

static void test_slip()
{
  slipMode.switchTo();
  const bytes in = packet(1, far_ip, modem_ip, {0xc0, 0xdb});
  receive(in);
  SENT();
  slipMode.loop();
  bytes want = {0xc0};
  for(uint8_t b : in)
  {
    if(b == 0xc0) want.insert(want.end(), {0xdb, 0xdc});
    else if(b == 0xdb) want.insert(want.end(), {0xdb, 0xdd});
    else want.push_back(b);
  }
  want.push_back(0xc0);
  SENT(want);
  host(want); // and back: to the network, any packet will do
  CHECK(transmitted.size() == 1 && transmitted[0] == in && pbufs == 0);
  transmitted.clear();
  dtr = dtrInactive;
  slipMode.loop();
  CHECK(currMode == &commandMode);
  dtr = dtrActive;
}

static void deliver()
{
#ifdef ZIMODEM_ESP32
  localTalkMode.relay.deliver();
  localTalkMode.udp.deliver();
#else
  // lwIP's callbacks, the packets in two pbufs
  for(uint16_t port : {1955, 1954})
    for(udp_pcb *u = udp_pcbs; u != NULL; u = u->next)
    {
      if(u->local_port != port) continue;
      CHECK(u->recv != NULL);
      WiFiUDP s;
      for(s.relay = port == 1955; s.parsePacket() > 0; s.in.clear())
      {
        size_t n = s.in.size(), half = n / 2;
        pbuf *p = pbuf_alloc(PBUF_RAW, half, PBUF_RAM), *q = pbuf_alloc(PBUF_RAW, n - half, PBUF_RAM);
        memcpy(p->payload, s.in.data(), half);
        memcpy(q->payload, s.in.data() + half, n - half);
        p->next = q;
        p->tot_len = n;
        ip_addr_t a;
        memcpy(a.b, s.from.b, 4);
        in_callback = true;
        u->recv(u->arg, u, p, &a, 1954);
        in_callback = false;
      }
    }
  CHECK(pbufs == 0);
#endif
}
static void localtalk_loop() { deliver(); localTalkMode.loop(); }

static void test_localtalk()
{
  WiFi.state = 0;
  CHECK(!localTalkMode.switchTo());
  WiFi.state = WL_CONNECTED;
  dtr = 0;
  sent.clear();
  CHECK(localTalkMode.switchTo());
  CHECK(currMode == &localTalkMode && udp_joined);
  // From the host: after our four bytes; too short, too long: not.
  host({0xc0, 0xc0, 5, 5, 0x81, 0xc0, 9, 5, 1, 0xdb, 0xdc, 0xdb, 0xdd, 0xc0, 1, 2, 0xc0});
  bytes big(604, 7);
  host(big);
  host({0xc0});
  CHECK(udp_out.size() == 2);
  CHECK(!direct_out.empty());
  CHECK((udp_out[0] == bytes{0xc0, 0xff, 0xee, 1, 5, 5, 0x81}));
  CHECK((udp_out[1] == bytes{0xc0, 0xff, 0xee, 1, 9, 5, 1, 0xc0, 0xdb}));
  // To the host: not our own, no odd sizes, and what follows them does come.
  udp_in.push_back(udp_out[0]);
  udp_in.push_back({1, 2, 3});
  udp_in.push_back(bytes(700, 1));
  udp_in.push_back({0, 0, 0, 9, 5, 5, 0x82, 0xc0, 0xdb});
  for(int i = 0; i < 4; i++) localtalk_loop();
  CHECK((sent == bytes{0xc0, 5, 5, 0x82, 0xdb, 0xdc, 0xdb, 0xdd, 0xc0}));
  sent.clear();
  bytes most(607, 0xc0);
  most[0] = 1;
  udp_in.push_back(most);
  room = 1000;
  localtalk_loop();
  CHECK(sent.empty());
  room = SER_WRITE_BUFSIZE - 1;
  localtalk_loop();
  CHECK(sent.size() == 2 + 2 * 603);
  sent.clear();
  // A burst, the serial port busy: all of it is taken from the stack at once.
  room = 0;
  for(uint8_t i = 0; i < 8; i++)
  {
    bytes p(4 + 600, i);
    udp_in.push_back(p);
  }
  deliver(); // without a loop() between
  CHECK(udp_in.empty() && sent.empty());
  room = SER_WRITE_BUFSIZE - 1;
  localtalk_loop();
  CHECK(sent.size() == 8 * 602 && sent[1] == 0 && sent[602 * 7 + 1] == 7);
  sent.clear();
  // A relay: its packets, not the multicasts, until it falls silent; its word
  // that it is there is no frame.
  relay_in.push_back({0, 0, 0, 0});
  udp_in.push_back({0, 0, 0, 9, 5, 5, 0x82});
  localtalk_loop();
  CHECK(sent.empty() && udp_in.empty() && relay_in.empty());
  relay_in.push_back({0, 0, 0, 9, 5, 5, 0x82});
  relay_in.push_back({0xc0, 0xff, 0xee, 1, 5, 5, 0x82});
  localtalk_loop();
  CHECK((sent == bytes{0xc0, 5, 5, 0x82, 0xc0}));
  sent.clear();
  now_ms += 5001;
  localTalkMode.loop();
  udp_in.push_back({0, 0, 0, 9, 6, 5, 0x82});
  localtalk_loop();
  CHECK((sent == bytes{0xc0, 6, 5, 0x82, 0xc0}));
  sent.clear();
  // More than the queue holds: whole frames, and then again.
  room = 0;
  for(int i = 0; i < 40; i++) udp_in.push_back(bytes(4 + 600, 7));
  localtalk_loop();
  udp_in.clear();
  room = SER_WRITE_BUFSIZE - 1;
  localtalk_loop();
  CHECK(sent.size() >= 8 * 602 && sent.size() % 602 == 0);
  sent.clear();
  udp_in.push_back({0, 0, 0, 9, 6, 5, 0x82});
  localtalk_loop();
  CHECK((sent == bytes{0xc0, 6, 5, 0x82, 0xc0}));
  sent.clear();
  // A router that needs no group: asked for by broadcast, then only it and we,
  // whatever a relay beside it says, until it falls silent.
  const bytes me = {0xc0, 0xff, 0xee, 1}, frame = {0xc0, 0xff, 0xee, 1, 9, 5, 1};
  auto to = [](std::initializer_list<uint8_t> ip, const bytes &b) { bytes p(ip); p.insert(p.end(), b.begin(), b.end()); return p; };
  now_ms += 6000;
  localtalk_loop();
  direct_out.clear();
  udp_out.clear();
  now_ms += 2000;
  localtalk_loop();
  localtalk_loop();
  CHECK(direct_out.size() == 1 && direct_out[0] == to({255, 255, 255, 255}, me));
  host({0xc0, 9, 5, 1, 0xc0});
  CHECK(udp_out.size() == 1 && udp_out[0] == frame);
  relay_in.push_back({0, 0, 0, 1});
  localtalk_loop();
  host({0xc0, 9, 5, 1, 0xc0});
  CHECK(udp_out.size() == 1 && direct_out.size() == 2 && direct_out[1] == to({10, 0, 0, 1}, frame));
  now_ms += 2000;
  localtalk_loop();
  CHECK(direct_out.size() == 3 && direct_out[2] == to({10, 0, 0, 1}, me));
  relay_in.push_back({0, 0, 0, 9, 5, 5, 0x82});
  udp_in.push_back({0, 0, 0, 9, 6, 5, 0x82});
  localtalk_loop();
  CHECK((sent == bytes{0xc0, 5, 5, 0x82, 0xc0}));
  sent.clear();
  relay_from = IPAddress(10, 0, 0, 2);
  relay_in.push_back({0, 0, 0, 9, 5, 5, 0x82});
  now_ms += 5500;
  localtalk_loop(); // silent for 5.5 s, whatever the relay sent
  CHECK(sent.empty());
  direct_out.clear();
  host({0xc0, 9, 5, 1, 0xc0});
  CHECK(udp_out.size() == 2 && direct_out.empty());
  relay_from = IPAddress(10, 0, 0, 1);
  // Its way out, and DTR's.
  host({0xc0, 0, 0xc0});
#ifdef ZIMODEM_ESP32
  udp_in.push_back({0, 0, 0, 9, 6, 5, 0x82}); // the port is still heard
  deliver();
#endif
  CHECK(currMode == &commandMode && !udp_joined);
  CHECK(localTalkMode.switchTo());
  dtr = 1;
  localtalk_loop();
  CHECK(currMode == &commandMode);
  dtr = 0;
  sent.clear();
  udp_out.clear();
}

// ---- a modem on a port
static void udp_open()
{
  int one = 1;
  udp_socket = socket(AF_INET, SOCK_DGRAM, 0);
  setsockopt(udp_socket, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  setsockopt(udp_socket, SOL_SOCKET, SO_REUSEPORT, &one, sizeof one);
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(1954);
  a.sin_addr.s_addr = inet_addr("239.192.76.84");
  in_addr lo = {htonl(INADDR_LOOPBACK)};
  ip_mreq m = {a.sin_addr, lo};
  if(bind(udp_socket, (sockaddr *)&a, sizeof a)
  || setsockopt(udp_socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m, sizeof m)
  || setsockopt(udp_socket, IPPROTO_IP, IP_MULTICAST_IF, &lo, sizeof lo))
    perror("LToUDP");
}

static int serve(int port)
{
  udp_open();
  own_mac[4] = port >> 8;
  own_mac[5] = port;
  int l = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if(bind(l, (sockaddr *)&a, sizeof a) || listen(l, 1)) { perror("port"); return 1; }
  int c = accept(l, NULL, NULL);
  setsockopt(c, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); // as a serial line
  std::string line;
  for(;;)
  {
    pollfd pf = {c, POLLIN, 0};
    poll(&pf, 1, 1);
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    now_ms = now.tv_sec * 1000 + now.tv_nsec / 1000000;
    uint8_t b[512];
    if(pf.revents)
    {
      ssize_t n = read(c, b, sizeof b);
      if(n <= 0) return 0;
      for(ssize_t i = 0; i < n; i++)
      {
        if(currMode != &commandMode) { host({b[i]}); continue; }
        sent.push_back(b[i]);
        if(b[i] != '\r') { line += (char)b[i]; continue; }
        const char *answer = line.compare(0, 2, "AT") == 0 ? "\r\nOK\r\n" : "";
        if(line.find("5517546") != std::string::npos) { pppMode.switchTo(); answer = "\r\nCONNECT\r\n"; }
        if(line.find("5517545") != std::string::npos) { slipMode.switchTo(); answer = "\r\nCONNECT\r\n"; }
        if(line.find("LOCALTALK") != std::string::npos && !localTalkMode.switchTo()) answer = "\r\nERROR\r\n";
        if(*answer) { printf("%s\n", line.c_str()); fflush(stdout); }
        sent.insert(sent.end(), answer, answer + strlen(answer));
        line.clear();
      }
    }
    for(bytes p : transmitted)
    {
      size_t h = (p[0] & 15) * 4;
      printf("protocol %d to %d.%d.%d.%d, %zu bytes\n", p[9], p[16], p[17], p[18], p[19], p.size());
      fflush(stdout);
      if(p[9] != 1 || p[h] != 8) continue;
      for(int i = 0; i < 4; i++) std::swap(p[12 + i], p[16 + i]);
      p[h] = 0;
      p[h + 2] = p[h + 3] = 0;
      uint16_t s = sum(&p[h], p.size() - h);
      p[h + 2] = s >> 8;
      p[h + 3] = s;
      receive(p);
    }
    transmitted.clear();
    if(currMode == &localTalkMode) deliver();
    if(currMode != &commandMode) currMode->loop();
    if(!sent.empty() && write(c, sent.data(), sent.size()) < 0) return 0;
    sent.clear();
  }
}

int main(int argc, char **argv)
{
  pinSupport[pinDTR] = true;
  wifi = {NULL, {'s', 't'}, stack_input, driver_output};
  netif_list = netif_default = &wifi;
  if(argc > 2)
  {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(1955);
    a.sin_addr.s_addr = inet_addr(argv[2]);
    direct_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if(bind(direct_socket, (sockaddr *)&a, sizeof a)) { perror(argv[2]); return 1; }
  }
  if(argc > 1) return serve(atoi(argv[1]));
  test_negotiation();
  test_packets();
  test_slip();
  test_localtalk();
  printf("%s\n", failures ? "FAILED" : "ok");
  return failures != 0;
}
