#if INCLUDE_SLIP
/*
   Copyright 2022-2026 Bo Zimmerman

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

/**
 * Basic design: The modem in SLIP mode behaves as a network card would for its
 * host computer.  Packets received over serial from the host are forwarded to the
 * network by the modem, with the same ip address as the modem.  Packets received
 * from the network FOR the modem's ip address are assumed to be for the host computer,
 * and are thus sent over serial to the computer to deal with using its own stack.
 */

void ZSLIPMode::sendPacketToSerial(struct pbuf *p)
{
  if(p == NULL) return;

  sserial.printb(SLIP_END);
  if(sserial.isSerialOut())
    serialOutDeque();

  struct pbuf *q = p;
  int total = 0;
  while(q != NULL)
  {
    uint8_t *payload = (uint8_t *)q->payload;
    int len = q->len;
    total += len;
    if(len >= 20)
    {
      uint8_t ihl = (payload[0] & 0x0F) * 4;
      uint8_t protocol = payload[9];

      if(protocol == 1 && len >= ihl + 2)
      {
        uint8_t icmp_type = payload[ihl];
        uint8_t icmp_code = payload[ihl + 1];
        debugPrintf("SLIP-RX IP packet: ver=%d proto=%d src=%d.%d.%d.%d dst=%d.%d.%d.%d ICMP: type=%d code=%d\n",
                    (payload[0] >> 4) & 0x0F,
                    protocol,
                    payload[12], payload[13], payload[14], payload[15],
                    payload[16], payload[17], payload[18], payload[19],
                    icmp_type, icmp_code);
      }
      else
      {
        debugPrintf("SLIP-RX IP packet: ver=%d proto=%d src=%d.%d.%d.%d dst=%d.%d.%d.%d\n",
                    (payload[0] >> 4) & 0x0F,
                    protocol,
                    payload[12], payload[13], payload[14], payload[15],
                    payload[16], payload[17], payload[18], payload[19]);
      }
    }
    for(int i = 0; i < len; i++)
    {
      uint8_t c = payload[i];

      if(c == SLIP_END)
      {
        sserial.printb(SLIP_ESC);
        sserial.printb(SLIP_ESC_END);
      }
      else
      if(c == SLIP_ESC)
      {
        sserial.printb(SLIP_ESC);
        sserial.printb(SLIP_ESC_ESC);
      }
      else
        sserial.printb(c);

      if((i % 64) == 0)
      {
        yield();
        if(sserial.isSerialOut())
          serialOutDeque();
      }
    }

    q = q->next;
  }

  sserial.printb(SLIP_END);
  if(sserial.isSerialOut())
    serialOutDeque();
  if(logFileOpen)
    logPrintf("SLIP-RX %d bytes\n", total);
  debugPrintf("SLIP-RX: %d bytes\n", total);
}

void ZSLIPMode::switchBackToCommandMode()
{
  debugPrintf("\r\nMode:Command\r\n");

  hostNet.stop();
  currMode = &commandMode;

  if(this->buf != 0)
  {
    free(this->buf);
    this->buf = 0;
  }
}

void ZSLIPMode::switchTo()
{
  debugPrintf("\r\nMode:SLIP\r\n");
  sserial.setFlowControlType(FCT_DISABLED);
  if(commandMode.getFlowControlType()==FCT_RTSCTS)
    sserial.setFlowControlType(FCT_RTSCTS);
  sserial.setPetsciiMode(false);
  sserial.setXON(true);

  this->curBufLen = 0;
  this->escaped = false;
  yield();
  delay(999);

  while(HWSerial.available() > 0)
    HWSerial.read();

  if(!hostNet.start())
    debugPrintf("SLIP: no network interface\n");

  currMode = &slipMode;
  debugPrintf("SLIP mode active\n\r");
}

void ZSLIPMode::serialIncoming()
{
  while(HWSerial.available() > 0)
  {
    uint8_t c = HWSerial.read();

    if(logFileOpen)
      logSerialIn(c);

    if(this->buf == 0)
    {
      this->buf = (uint8_t *)malloc(4096);
      if(this->buf == 0)
        return;
      this->maxBufSize = 4096;
      this->curBufLen = 0;
    }

    if(c == SLIP_END)
    {
      if(this->curBufLen > 0)
      {
        if(logFileOpen)
          logPrintf("SLIP-TX: %d bytes\n", this->curBufLen);
        debugPrintf("SLIP-TX: %d bytes\n", this->curBufLen);

        hostNet.send(this->buf, this->curBufLen);

        this->curBufLen = 0;
        this->escaped = false;
      }
    }
    else
    if(c == SLIP_ESC)
    {
      this->escaped = true;
    }
    else
    if((c == SLIP_ESC_END) && (this->escaped))
    {
      if(this->curBufLen < this->maxBufSize)
        this->buf[this->curBufLen++] = SLIP_END;
      this->escaped = false;
    }
    else
    if((c == SLIP_ESC_ESC) && (this->escaped))
    {
      if(this->curBufLen < this->maxBufSize)
        this->buf[this->curBufLen++] = SLIP_ESC;
      this->escaped = false;
    }
    else
    if(this->escaped)
    {
      debugPrintf("SLIP Protocol Error: unexpected 0x%02X after ESC\n", c);
      if(logFileOpen)
        logPrintln("SLIP error.");
      this->curBufLen = 0;
      this->escaped = false;
    }
    else
    {
      if(this->curBufLen < this->maxBufSize)
        this->buf[this->curBufLen++] = c;
    }

    if(this->curBufLen >= this->maxBufSize)
    {
      int newSize = this->maxBufSize * 2;
      if(newSize > 65536)
      {
        debugPrintf("SLIP: packet too large, discarding\n");
        this->curBufLen = 0;
        this->escaped = false;
      }
      else
      {
        uint8_t *newBuf = (uint8_t *)malloc(newSize);
        if(newBuf != NULL)
        {
          memcpy(newBuf, this->buf, this->curBufLen);
          maxBufSize = newSize;
          free(this->buf);
          this->buf = newBuf;
        }
        else
          this->curBufLen = 0;
      }
    }
  }
}

void ZSLIPMode::loop()
{
  if(hostNet.hungUp())
  {
    logPrintln("Hangup: DTR");
    switchBackToCommandMode();
    return;
  }
  // A packet at a time, when it fits: reading the serial port goes on between.
  if(serialOutBufferBytesRemaining() > SER_WRITE_BUFSIZE / 2)
  {
    struct pbuf *p = hostNet.next();
    if(p != NULL)
    {
      sendPacketToSerial(p);
      pbuf_free(p);
    }
  }
  if(sserial.isSerialOut())
    serialOutDeque();
  logFileLoop();
}

#endif /* INCLUDE_SLIP */
