#if INCLUDE_LOCALTALK
/*
   Copyright 2026 Bo Zimmerman

   Licensed under the Apache License, Version 2.0 (the "License");
   you may not use this file except in compliance with the License.
   You may obtain a copy of the License at

     http://www.apache.org/licenses/LICENSE-2.0

   Unless required by applicable law or agreed to in writing, software
   distributed under the License is distributed on an "AS IS" BASIS,
   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
   See the License for the specific language governing permissions and
   limitations under the License.
*/
#ifdef ZIMODEM_ESP32
# include <AsyncUDP.h>
#else
# include <WiFiUdp.h>
# include <lwip/udp.h>
# include <lwip/pbuf.h>
#endif

#define LTOUDP_PORT 1954
#define LLAP_MAX 603 // a frame, without its check bytes
#define LT_RELAY_PORT 1955 // a relay's, to this modem alone (dvi-feather-terminal's tools/ltoudp.py)
#define LT_RELAY_MS 5000   // it says something every 2 s, frames or not
#define LT_ROUTER_PORT 1956 // a router's that takes frames without the group (dvi-feather-terminal's tools/router)
#define LT_HELLO_MS 2000    // to it, or in search of one

/**
 * LocalTalk for the host computer on the serial port, carried as LToUDP: each
 * frame a UDP packet to the multicast group 239.192.76.84, after four bytes that
 * tell its sender, as emulators and routers to EtherTalk have it.  On the serial
 * port the frames are SLIP's: LLAP's three bytes (to, from, type) and the data.
 * What comes from the network goes at once into a queue of our own.  AppleTalk
 * answers in bursts of eight, which WiFi delivers together, and the ESP32's
 * sockets (WiFiUDP) keep six packets: the stack's task goes before ours, so the
 * rest was lost however soon loop() looked.  AsyncUDP has no such limit.  The
 * ESP8266's WiFiUDP keeps five until loop() looks (rxBufMaxDepth), so there lwIP
 * calls us instead of it; it only opens the ports, and sends.
 * Multicasts are slow and unacknowledged over WiFi, and wait for a beacon while
 * any station of the network sleeps.  A relay on the wired side may send all of
 * the group's packets to LT_RELAY_PORT here instead: while it is heard, the
 * multicasts are dropped.
 * Better still a router that needs no multicasts either way.  Every 2 s our four
 * bytes alone go to its LT_ROUTER_PORT, by broadcast until one answers with
 * 0 0 0 1 to LT_RELAY_PORT here; frames then go between the two addresses only.
 * When it has been silent for 5 s, the group is used again.
 * A frame of the one byte 0 from the host ends the mode, as dropping DTR does.
 */
class ZLocalTalkMode: public ZMode
{
private:
#ifdef ZIMODEM_ESP32
  AsyncUDP udp;
  AsyncUDP relay;
  SemaphoreHandle_t lock = NULL; // the queue is there, while its writer (AsyncUDP's task) has it
#else
  WiFiUDP udp;
  WiFiUDP relay;
#endif
  uint8_t *queue = NULL; // frames for the host, each after its length (2 bytes)
  unsigned queueSize = 0; // a power of 2
  volatile unsigned queueIn = 0;  // counts: only the writer changes this one,
  volatile unsigned queueOut = 0; // and only loop() this one
  volatile bool relayed = false;
  volatile uint32_t router = 0; // its address, once it has answered; 0: the group is used
  unsigned long helloSent = 0;
  volatile unsigned long relayHeard = 0;
  bool escaped = false;
  bool tooLong = false;
  int len = 0;
  uint8_t id[4]; // ours, to know our own packets by
  uint8_t frame[LLAP_MAX];
  void close();
  void switchBackToCommandMode();
  void sendFrame();
  void put(uint8_t c);
#ifdef ZIMODEM_ESP32
  void received(AsyncUDPPacket &p, bool isRelay);
#else
  bool hear(uint16_t port); // false: not open
  static void received(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *from, u16_t port);
#endif
  void packet(const uint8_t *in, int n, bool isRelay, uint32_t from);
  void sendTo(uint32_t to, uint16_t port, const uint8_t *data, int n);
  void hello();
  uint8_t unqueueByte();

public:
  bool switchTo(); // false: no network
  void serialIncoming();
  void loop();
};

#endif /* INCLUDE_LOCALTALK */
