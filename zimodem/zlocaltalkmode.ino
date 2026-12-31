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
#if INCLUDE_LOCALTALK

#define LT_END 0xC0
#define LT_ESC 0xDB
#define LT_ESC_END 0xDC
#define LT_ESC_ESC 0xDD

bool ZLocalTalkMode::switchTo()
{
  if(WiFi.status() != WL_CONNECTED)
    return false;
  IPAddress group(239, 192, 76, 84);
  uint8_t mac[6];
  WiFi.macAddress(mac);
  memcpy(id, mac + 2, 4);
#ifdef ZIMODEM_ESP32
  queueSize = 16384;
#else
  queueSize = 8192;
#endif
  while(((queue = (uint8_t *)malloc(queueSize)) == NULL) && (queueSize > 2048))
    queueSize /= 2;
  if(queue == NULL)
    return false;
  queueIn = queueOut = 0;
  relayed = false;
  router = 0;
#ifdef ZIMODEM_ESP32
  WiFi.setSleep(false); // asleep it gets multicasts late, or not at all
  if(lock == NULL)
    lock = xSemaphoreCreateMutex();
  udp.onPacket([this](AsyncUDPPacket &p) { received(p, false); });
  relay.onPacket([this](AsyncUDPPacket &p) { received(p, true); });
  bool joined = (lock != NULL) && udp.listenMulticast(group, LTOUDP_PORT);
#else
  bool joined = udp.beginMulticast(WiFi.localIP(), group, LTOUDP_PORT) && hear(LTOUDP_PORT);
#endif
  if(!joined)
  {
    close();
    return false;
  }
#ifdef ZIMODEM_ESP32
  relay.listen(LT_RELAY_PORT); // without it: the multicasts only
#else
  if(relay.begin(LT_RELAY_PORT))
    hear(LT_RELAY_PORT);
#endif

  sserial.setFlowControlType(FCT_DISABLED);
  if(commandMode.getFlowControlType()==FCT_RTSCTS)
    sserial.setFlowControlType(FCT_RTSCTS);
  sserial.setPetsciiMode(false);
  sserial.setXON(true);
  len = 0;
  escaped = tooLong = false;
  hostNet.hungUp(); // from DTR as it is now
  currMode = &localTalkMode;
  hello();
  debugPrintf("LocalTalk mode active\r\n");
  return true;
}

void ZLocalTalkMode::close()
{
#ifdef ZIMODEM_ESP32
  udp.close(); // it still hears the port: received() drops that
  relay.close();
  if(lock != NULL)
    xSemaphoreTake(lock, portMAX_DELAY);
#else
  udp.stop();
  relay.stop();
#endif
  free(queue);
  queue = NULL;
#ifdef ZIMODEM_ESP32
  if(lock != NULL)
    xSemaphoreGive(lock);
#endif
}

void ZLocalTalkMode::switchBackToCommandMode()
{
  debugPrintf("\r\nMode:Command\r\n");
  close();
  currMode = &commandMode;
}

// To one address, or all of the network's.
void ZLocalTalkMode::sendTo(uint32_t to, uint16_t port, const uint8_t *data, int n)
{
#ifdef ZIMODEM_ESP32
  udp.writeTo(data, n, IPAddress(to), port);
#else
  if(!udp.beginPacket(IPAddress(to), port))
    return;
  udp.write(data, n);
  udp.endPacket();
#endif
}

void ZLocalTalkMode::hello()
{
  helloSent = millis();
  uint32_t to = router;
  sendTo(to ? to : 0xffffffffu, LT_ROUTER_PORT, id, 4);
}

void ZLocalTalkMode::sendFrame()
{
  static uint8_t out[4 + LLAP_MAX]; // not on the ESP8266's 4 KB stack
  memcpy(out, id, 4);
  memcpy(out + 4, frame, len);
  uint32_t to = router;
  if(to)
  {
    sendTo(to, LT_ROUTER_PORT, out, 4 + len);
    return;
  }
#ifdef ZIMODEM_ESP32
  udp.writeTo(out, 4 + len, IPAddress(239, 192, 76, 84), LTOUDP_PORT);
#else
  if(!udp.beginPacketMulticast(IPAddress(239, 192, 76, 84), LTOUDP_PORT, WiFi.localIP()))
    return;
  udp.write(out, 4 + len);
  udp.endPacket();
#endif
}

void ZLocalTalkMode::serialIncoming()
{
  while(HWSerial.available() > 0)
  {
    uint8_t c = HWSerial.read();
    if(logFileOpen)
      logSerialIn(c);
    if(c == LT_END)
    {
      bool leave = (len == 1) && (frame[0] == 0) && !tooLong;
      if((len >= 3) && !tooLong && !escaped)
        sendFrame();
      len = 0;
      escaped = tooLong = false;
      if(leave)
      {
        switchBackToCommandMode(); // the rest is for it
        return;
      }
      continue;
    }
    if(c == LT_ESC)
    {
      escaped = true;
      continue;
    }
    if(escaped)
      c = (c == LT_ESC_END) ? LT_END : (c == LT_ESC_ESC) ? LT_ESC : c;
    escaped = false;
    if(len < LLAP_MAX)
      frame[len++] = c;
    else
      tooLong = true;
  }
}

void ZLocalTalkMode::put(uint8_t c)
{
  if((c == LT_END) || (c == LT_ESC))
  {
    sserial.printb(LT_ESC);
    c = (c == LT_END) ? LT_ESC_END : LT_ESC_ESC;
  }
  sserial.printb(c);
}

uint8_t ZLocalTalkMode::unqueueByte()
{
  uint8_t c = queue[queueOut % queueSize];
  queueOut = queueOut + 1;
  return c;
}

// A packet into the queue, whole or not at all. In AsyncUDP's task or lwIP's
// callback: nothing of the serial port's here.
void ZLocalTalkMode::packet(const uint8_t *in, int n, bool isRelay, uint32_t from)
{
  if(isRelay && (n >= 4) && (n <= 4 + LLAP_MAX))
  {
    static const uint8_t direct[4] = {0, 0, 0, 1};
    if((router == 0) && (n == 4) && (memcmp(in, direct, 4) == 0))
      router = from;
    if((router != 0) && (from != router))
      return; // a relay beside it would bring everything twice
    relayHeard = millis();
    relayed = true;
  }
  if((n < 4 + 3) || (n > 4 + LLAP_MAX) || (relayed && !isRelay) || (memcmp(in, id, 4) == 0))
    return;
  n -= 4;
  unsigned at = queueIn;
  if(queueSize - (at - queueOut) < (unsigned)n + 2)
    return;
  queue[at++ % queueSize] = n >> 8;
  queue[at++ % queueSize] = n;
  for(int i = 0; i < n; i++)
    queue[at++ % queueSize] = in[4 + i];
  __sync_synchronize(); // there before loop() counts it, on the other core too
  queueIn = at;
}

#ifdef ZIMODEM_ESP32
void ZLocalTalkMode::received(AsyncUDPPacket &p, bool isRelay)
{
  xSemaphoreTake(lock, portMAX_DELAY);
  if(queue != NULL)
    packet(p.data(), p.length(), isRelay, (uint32_t)p.remoteIP());
  xSemaphoreGive(lock);
}
#else
// The port's packets from lwIP itself, in place of WiFiUDP.
bool ZLocalTalkMode::hear(uint16_t port)
{
  for(struct udp_pcb *pcb = udp_pcbs; pcb != NULL; pcb = pcb->next)
    if(pcb->local_port == port)
    {
      udp_recv(pcb, received, this);
      return true;
    }
  return false;
}

// In the stack's callback, between two rounds of loop() or in a yield(): no
// serial port and no yield() here.
void ZLocalTalkMode::received(void *arg, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *from, u16_t port)
{
  static uint8_t in[4 + LLAP_MAX]; // not on the ESP8266's 4 KB stack
  ZLocalTalkMode *mode = (ZLocalTalkMode *)arg;
  int n = p->tot_len;
  if((mode->queue != NULL) && (n <= (int)sizeof(in)) && (pbuf_copy_partial(p, in, n, 0) == n))
    mode->packet(in, n, pcb->local_port == LT_RELAY_PORT, (uint32_t)IPAddress(*from));
  pbuf_free(p);
}
#endif

void ZLocalTalkMode::loop()
{
  if(hostNet.hungUp())
  {
    logPrintln("Hangup: DTR");
    switchBackToCommandMode();
    return;
  }
  unsigned long heard = relayHeard; // before millis(): the task may set it between
  if(relayed && (millis() - heard > LT_RELAY_MS))
  {
    router = 0;
    relayed = false;
  }
  if(millis() - helloSent >= LT_HELLO_MS)
    hello();
  // Whole frames, when they fit however many of their bytes take two: reading
  // the serial port goes on between.
  while((queueIn != queueOut) && (serialOutBufferBytesRemaining() > 2 * LLAP_MAX + 2))
  {
    int n = unqueueByte() << 8;
    n |= unqueueByte();
    sserial.printb(LT_END);
    while(n-- > 0)
      put(unqueueByte());
    sserial.printb(LT_END);
  }
  if(sserial.isSerialOut())
    serialOutDeque();
  logFileLoop();
}

#endif
