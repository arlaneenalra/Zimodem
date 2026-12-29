#if INCLUDE_PPP

static const uint16_t fcstab[256] = {
  0x0000, 0x1189, 0x2312, 0x329b, 0x4624, 0x57ad, 0x6536, 0x74bf,
  0x8c48, 0x9dc1, 0xaf5a, 0xbed3, 0xca6c, 0xdbe5, 0xe97e, 0xf8f7,
  0x1081, 0x0108, 0x3393, 0x221a, 0x56a5, 0x472c, 0x75b7, 0x643e,
  0x9cc9, 0x8d40, 0xbfdb, 0xae52, 0xdaed, 0xcb64, 0xf9ff, 0xe876,
  0x2102, 0x308b, 0x0210, 0x1399, 0x6726, 0x76af, 0x4434, 0x55bd,
  0xad4a, 0xbcc3, 0x8e58, 0x9fd1, 0xeb6e, 0xfae7, 0xc87c, 0xd9f5,
  0x3183, 0x200a, 0x1291, 0x0318, 0x77a7, 0x662e, 0x54b5, 0x453c,
  0xbdcb, 0xac42, 0x9ed9, 0x8f50, 0xfbef, 0xea66, 0xd8fd, 0xc974,
  0x4204, 0x538d, 0x6116, 0x709f, 0x0420, 0x15a9, 0x2732, 0x36bb,
  0xce4c, 0xdfc5, 0xed5e, 0xfcd7, 0x8868, 0x99e1, 0xab7a, 0xbaf3,
  0x5285, 0x430c, 0x7197, 0x601e, 0x14a1, 0x0528, 0x37b3, 0x263a,
  0xdecd, 0xcf44, 0xfddf, 0xec56, 0x98e9, 0x8960, 0xbbfb, 0xaa72,
  0x6306, 0x728f, 0x4014, 0x519d, 0x2522, 0x34ab, 0x0630, 0x17b9,
  0xef4e, 0xfec7, 0xcc5c, 0xddd5, 0xa96a, 0xb8e3, 0x8a78, 0x9bf1,
  0x7387, 0x620e, 0x5095, 0x411c, 0x35a3, 0x242a, 0x16b1, 0x0738,
  0xffcf, 0xee46, 0xdcdd, 0xcd54, 0xb9eb, 0xa862, 0x9af9, 0x8b70,
  0x8408, 0x9581, 0xa71a, 0xb693, 0xc22c, 0xd3a5, 0xe13e, 0xf0b7,
  0x0840, 0x19c9, 0x2b52, 0x3adb, 0x4e64, 0x5fed, 0x6d76, 0x7cff,
  0x9489, 0x8500, 0xb79b, 0xa612, 0xd2ad, 0xc324, 0xf1bf, 0xe036,
  0x18c1, 0x0948, 0x3bd3, 0x2a5a, 0x5ee5, 0x4f6c, 0x7df7, 0x6c7e,
  0xa50a, 0xb483, 0x8618, 0x9791, 0xe32e, 0xf2a7, 0xc03c, 0xd1b5,
  0x2942, 0x38cb, 0x0a50, 0x1bd9, 0x6f66, 0x7eef, 0x4c74, 0x5dfd,
  0xb58b, 0xa402, 0x9699, 0x8710, 0xf3af, 0xe226, 0xd0bd, 0xc134,
  0x39c3, 0x284a, 0x1ad1, 0x0b58, 0x7fe7, 0x6e6e, 0x5cf5, 0x4d7c,
  0xc60c, 0xd785, 0xe51e, 0xf497, 0x8028, 0x91a1, 0xa33a, 0xb2b3,
  0x4a44, 0x5bcd, 0x6956, 0x78df, 0x0c60, 0x1de9, 0x2f72, 0x3efb,
  0xd68d, 0xc704, 0xf59f, 0xe416, 0x90a9, 0x8120, 0xb3bb, 0xa232,
  0x5ac5, 0x4b4c, 0x79d7, 0x685e, 0x1ce1, 0x0d68, 0x3ff3, 0x2e7a,
  0xe70e, 0xf687, 0xc41c, 0xd595, 0xa12a, 0xb0a3, 0x8238, 0x93b1,
  0x6b46, 0x7acf, 0x4854, 0x59dd, 0x2d62, 0x3ceb, 0x0e70, 0x1ff9,
  0xf78f, 0xe606, 0xd49d, 0xc514, 0xb1ab, 0xa022, 0x92b9, 0x8330,
  0x7bc7, 0x6a4e, 0x58d5, 0x495c, 0x3de3, 0x2c6a, 0x1ef1, 0x0f78
};

uint16_t ZPPPMode::calculateFCS(uint8_t *data, int len)
{
  uint16_t fcs = 0xFFFF;
  for(int i = 0; i < len; i++)
    fcs = (fcs >> 8) ^ fcstab[(fcs ^ data[i]) & 0xFF];
  return fcs ^ 0xFFFF;
}

void ZPPPMode::sendPPPFrame(uint16_t protocol, uint8_t *data, int len)
{
  uint8_t header[4];
  header[0] = 0xFF;
  header[1] = 0x03;
  header[2] = (protocol >> 8) & 0xFF;
  header[3] = protocol & 0xFF;

  uint16_t fcs = 0xFFFF;
  for(int i = 0; i < 4; i++)
    fcs = (fcs >> 8) ^ fcstab[(fcs ^ header[i]) & 0xFF];
  for(int i = 0; i < len; i++)
    fcs = (fcs >> 8) ^ fcstab[(fcs ^ data[i]) & 0xFF];
  fcs ^= 0xFFFF;

  sserial.printb(PPP_FLAG);
  if(sserial.isSerialOut())
    serialOutDeque();

  for(int i = 0; i < 4; i++)
  {
    uint8_t c = header[i];
    if(c == PPP_FLAG || c == PPP_ESCAPE || c < 0x20)
    {
      sserial.printb(PPP_ESCAPE);
      sserial.printb(c ^ PPP_TRANS);
    }
    else
      sserial.printb(c);
  }

  for(int i = 0; i < len; i++)
  {
    uint8_t c = data[i];
    if(c == PPP_FLAG || c == PPP_ESCAPE || c < 0x20)
    {
      sserial.printb(PPP_ESCAPE);
      sserial.printb(c ^ PPP_TRANS);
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

  uint8_t fcs_bytes[2];
  fcs_bytes[0] = fcs & 0xFF;
  fcs_bytes[1] = (fcs >> 8) & 0xFF;
  for(int i = 0; i < 2; i++)
  {
    uint8_t c = fcs_bytes[i];
    if(c == PPP_FLAG || c == PPP_ESCAPE || c < 0x20)
    {
      sserial.printb(PPP_ESCAPE);
      sserial.printb(c ^ PPP_TRANS);
    }
    else
      sserial.printb(c);
  }

  sserial.printb(PPP_FLAG);
  if(sserial.isSerialOut())
    serialOutDeque();

  debugPrintf("PPP-TX: proto=0x%04X len=%d\n", protocol, len);
}


void ZPPPMode::sendControlPacket(uint16_t protocol, uint8_t code, uint8_t id, uint8_t *data, int len)
{
  uint8_t packet[1500];
  if(len > (int)sizeof(packet) - 4)
    len = sizeof(packet) - 4;
  packet[0] = code;
  packet[1] = id;
  packet[2] = ((len + 4) >> 8) & 0xFF;
  packet[3] = (len + 4) & 0xFF;
  if(len > 0)
    memcpy(packet + 4, data, len);

  sendPPPFrame(protocol, packet, len + 4);
}

void ZPPPMode::sendLCPPacket(uint8_t code, uint8_t id, uint8_t *data, int len)
{
  sendControlPacket(PPP_PROTOCOL_LCP, code, id, data, len);
}

void ZPPPMode::sendIPCPPacket(uint8_t code, uint8_t id, uint8_t *data, int len)
{
  sendControlPacket(PPP_PROTOCOL_IPCP, code, id, data, len);
}

// The answer to a Configure-Request's options (RFC 1661, 5.2 - 5.4), and the
// options that go into it: a Reject with those the modem does not have, else a
// Nak with the address the host is to use, else an Ack.  0: malformed.
uint8_t ZPPPMode::answerOptions(uint16_t protocol, uint8_t *data, int len, uint8_t *answer, int *answerLen)
{
  uint8_t code = LCP_CONF_ACK;
  *answerLen = 0;
  for(int i = 0; i < len; i += data[i + 1])
  {
    if((i + 2 > len) || (data[i + 1] < 2) || (i + data[i + 1] > len))
      return 0;
    uint8_t *opt = data + i;
    uint8_t want = LCP_CONF_ACK;
    uint8_t ip[4];
    if(protocol == PPP_PROTOCOL_LCP)
    {
      // MRU, character map, magic number; protocol and address field
      // compression only say what the host can receive: no harm in that.
      if((opt[0] != 1) && (opt[0] != 2) && (opt[0] != 5) && (opt[0] != 7) && (opt[0] != 8))
        want = LCP_CONF_REJ;
    }
    else
    if((opt[0] != 3) || (opt[1] != 6)) // an ip address is all there is
      want = LCP_CONF_REJ;
    else
    {
      IPAddress wifiIP = WiFi.localIP();
      for(int b = 0; b < 4; b++)
        ip[b] = wifiIP[b];
      if(memcmp(opt + 2, ip, 4) != 0)
        want = LCP_CONF_NAK;
    }
    if((want == LCP_CONF_REJ && code != LCP_CONF_REJ)
    || (want == LCP_CONF_NAK && code == LCP_CONF_ACK))
    {
      code = want; // only the options that are the reason for it
      *answerLen = 0;
    }
    if(want == code)
    {
      memcpy(answer + *answerLen, opt, opt[1]);
      if(want == LCP_CONF_NAK)
        memcpy(answer + *answerLen + 2, ip, 4);
      *answerLen += opt[1];
    }
  }
  return code;
}

void ZPPPMode::handleLCP(uint8_t *data, int len)
{
  uint8_t code = data[0];
  uint8_t id = data[1];

  debugPrintf("PPP-RX LCP: code=%d id=%d\n", code, id);

  switch(code)
  {
    case LCP_CONF_REQ:
    {
      uint8_t answer[256];
      int answerLen;
      if(len - 4 > (int)sizeof(answer))
        return;
      uint8_t reply = answerOptions(PPP_PROTOCOL_LCP, data + 4, len - 4, answer, &answerLen);
      if(reply == 0)
        return;
      if(state == PPP_OPENED) // the host starts anew
      {
        state = PPP_ESTABLISH;
        lcpOpened = false;
        ipcpOpened = false;
      }
      sendLCPPacket(reply, id, answer, answerLen);
      if((reply == LCP_CONF_ACK) && !lcpOpened)
      {
        lcpOpened = true;
        lcpId++;
        sendLCPPacket(LCP_CONF_REQ, lcpId, NULL, 0);
      }
      break;
    }
    case LCP_CONF_ACK:
      if(lcpOpened)
        state = PPP_OPENED;
      break;
    case LCP_ECHO_REQ:
      if(len >= 8)
      {
        memset(data + 4, 0, 4); // the modem's magic number: it asked for none
        sendLCPPacket(LCP_ECHO_REPLY, id, data + 4, len - 4);
      }
      break;
    case LCP_TERM_REQ:
      sendLCPPacket(LCP_TERM_ACK, id, NULL, 0);
      switchBackToCommandMode();
      break;
  }
}

void ZPPPMode::handleIPCP(uint8_t *data, int len)
{
  uint8_t code = data[0];
  uint8_t id = data[1];

  debugPrintf("PPP-RX IPCP: code=%d id=%d\n", code, id);

  switch(code)
  {
    case LCP_CONF_REQ:
    {
      uint8_t answer[256];
      int answerLen;
      if(len - 4 > (int)sizeof(answer))
        return;
      uint8_t reply = answerOptions(PPP_PROTOCOL_IPCP, data + 4, len - 4, answer, &answerLen);
      if(reply == 0)
        return;
      sendIPCPPacket(reply, id, answer, answerLen);

      if((reply == LCP_CONF_ACK) && !ipcpOpened)
      {
        ipcpOpened = true;
        ipcpId++;
        uint8_t ipReq[6];
        IPAddress wifiIP = WiFi.localIP();
        ipReq[0] = 3;
        ipReq[1] = 6;
        ipReq[2] = wifiIP[0];
        ipReq[3] = wifiIP[1];
        ipReq[4] = wifiIP[2];
        ipReq[5] = wifiIP[3];
        sendIPCPPacket(LCP_CONF_REQ, ipcpId, ipReq, 6);
      }
      break;
    }
    case LCP_CONF_NAK:
    case LCP_CONF_REJ: // the host does not like the modem's address: it needs none
      ipcpId++;
      sendIPCPPacket(LCP_CONF_REQ, ipcpId, NULL, 0);
      break;
    case LCP_CONF_ACK:
      debugPrintf("PPP: IPCP opened, IP forwarding active\n");
      break;
  }
}

void ZPPPMode::handleIPPacket(uint8_t *data, int len)
{
  if(state != PPP_OPENED || !ipcpOpened)
    return;

  hostNet.send(data, len);
}

void ZPPPMode::processPPPFrame(uint8_t *data, int len)
{
  if(len < 6)
    return;

  uint16_t fcs = calculateFCS(data, len - 2);
  uint16_t recv_fcs = data[len - 2] | (data[len - 1] << 8);

  if(fcs != recv_fcs)
  {
    debugPrintf("PPP: FCS error\n");
    return;
  }

  if(data[0] != 0xFF || data[1] != 0x03)
    return;

  uint16_t protocol = (data[2] << 8) | data[3];
  uint8_t *payload = data + 4;
  int payloadLen = len - 6;

  if((protocol == PPP_PROTOCOL_LCP) || (protocol == PPP_PROTOCOL_IPCP))
  {
    int packetLen = (payloadLen < 4) ? 0 : ((payload[2] << 8) | payload[3]);
    if((packetLen < 4) || (packetLen > payloadLen))
      return;
    payloadLen = packetLen; // without any padding
  }

  switch(protocol)
  {
    case PPP_PROTOCOL_LCP:
      handleLCP(payload, payloadLen);
      break;
    case PPP_PROTOCOL_IPCP:
      handleIPCP(payload, payloadLen);
      break;
    case PPP_PROTOCOL_IP:
      handleIPPacket(payload, payloadLen);
      break;
    default: // the host may stop asking for it
      if(state == PPP_OPENED)
        sendLCPPacket(LCP_PROTO_REJ, ++lcpId, data + 2, len - 4);
      break;
  }
}

void ZPPPMode::sendPacketToSerial(struct pbuf *p)
{
  if(p == NULL || state != PPP_OPENED || !ipcpOpened)
    return;

  struct pbuf *q = p;
  int total = 0;
  uint8_t tempBuf[1600];

  while(q != NULL)
  {
    uint8_t *payload = (uint8_t *)q->payload;
    int len = q->len;
    memcpy(tempBuf + total, payload, len);
    total += len;
    q = q->next;
  }

  if(total >= 20)
  {
    debugPrintf("PPP-RX IP packet: ver=%d proto=%d src=%d.%d.%d.%d dst=%d.%d.%d.%d\n",
                (tempBuf[0] >> 4) & 0x0F,
                tempBuf[9],
                tempBuf[12], tempBuf[13], tempBuf[14], tempBuf[15],
                tempBuf[16], tempBuf[17], tempBuf[18], tempBuf[19]);
  }

  sendPPPFrame(PPP_PROTOCOL_IP, tempBuf, total);
}

void ZPPPMode::switchBackToCommandMode()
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

void ZPPPMode::switchTo()
{
  debugPrintf("\r\nMode:PPP\r\n");
  sserial.setFlowControlType(FCT_DISABLED);
  if(commandMode.getFlowControlType()==FCT_RTSCTS)
    sserial.setFlowControlType(FCT_RTSCTS);
  sserial.setPetsciiMode(false);
  sserial.setXON(true);

  this->curBufLen = 0;
  this->escaped = false;
  this->state = PPP_ESTABLISH;
  this->lcpOpened = false;
  this->ipcpOpened = false;
  this->lcpId = 0;
  this->ipcpId = 0;

  yield();
  delay(999);

  while(HWSerial.available() > 0)
    HWSerial.read();

  if(!hostNet.start())
    debugPrintf("PPP: no network interface\n");

  currMode = &pppMode;
  debugPrintf("PPP mode active\n\r");
}

void ZPPPMode::serialIncoming()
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

    if(c == PPP_FLAG)
    {
      this->escaped = false; // an escape just before it gives the frame up
      if(this->curBufLen > 0)
      {
        processPPPFrame(this->buf, this->curBufLen);
        if(currMode != this) // hung up: the rest is for command mode
          return;
        this->curBufLen = 0;
      }
    }
    else
    if(c == PPP_ESCAPE)
    {
      this->escaped = true;
    }
    else
    {
      if(this->escaped)
      {
        c ^= PPP_TRANS;
        this->escaped = false;
      }

      if(this->curBufLen < this->maxBufSize)
        this->buf[this->curBufLen++] = c;
    }

    if(this->curBufLen >= this->maxBufSize)
    {
      int newSize = this->maxBufSize * 2;
      if(newSize > 65536)
      {
        debugPrintf("PPP: packet too large, discarding\n");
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

void ZPPPMode::loop()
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

#endif
