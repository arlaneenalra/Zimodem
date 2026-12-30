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
#ifdef ZIMODEM_ESP32
  WiFi.setSleep(false); // asleep it gets multicasts late, or not at all
  if(!udp.beginMulticast(group, LTOUDP_PORT))
#else
  if(!udp.beginMulticast(WiFi.localIP(), group, LTOUDP_PORT))
#endif
    return false;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  memcpy(id, mac + 2, 4);

  sserial.setFlowControlType(FCT_DISABLED);
  if(commandMode.getFlowControlType()==FCT_RTSCTS)
    sserial.setFlowControlType(FCT_RTSCTS);
  sserial.setPetsciiMode(false);
  sserial.setXON(true);
  len = 0;
  escaped = tooLong = false;
  hostNet.hungUp(); // from DTR as it is now
  currMode = &localTalkMode;
  debugPrintf("LocalTalk mode active\r\n");
  return true;
}

void ZLocalTalkMode::switchBackToCommandMode()
{
  debugPrintf("\r\nMode:Command\r\n");
  udp.stop();
  currMode = &commandMode;
}

void ZLocalTalkMode::sendFrame()
{
#ifdef ZIMODEM_ESP32
  if(!udp.beginMulticastPacket())
#else
  if(!udp.beginPacketMulticast(IPAddress(239, 192, 76, 84), LTOUDP_PORT, WiFi.localIP()))
#endif
    return;
  udp.write(id, 4);
  udp.write(frame, len);
  udp.endPacket();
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

void ZLocalTalkMode::loop()
{
  if(hostNet.hungUp())
  {
    logPrintln("Hangup: DTR");
    switchBackToCommandMode();
    return;
  }
  // A packet at a time, when it fits however many of its bytes take two: reading
  // the serial port goes on between.
  if(serialOutBufferBytesRemaining() > 2 * LLAP_MAX + 2)
  {
    static uint8_t in[4 + LLAP_MAX]; // not on the ESP8266's 4 KB stack
    int n = udp.parsePacket();
    bool fits = (n >= 4 + 3) && (n <= (int)sizeof(in)) && (udp.read(in, n) == n);
    while((n > 0) && !fits && (udp.available() > 0))
      udp.read(); // the ESP32's gives no other packet before this one is read
    if(fits && (memcmp(in, id, 4) != 0))
    {
      sserial.printb(LT_END);
      for(int i = 4; i < n; i++)
        put(in[i]);
      sserial.printb(LT_END);
    }
  }
  if(sserial.isSerialOut())
    serialOutDeque();
  logFileLoop();
}

#endif
