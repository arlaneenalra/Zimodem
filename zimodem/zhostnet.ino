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
#if INCLUDE_SLIP || INCLUDE_PPP

// Queue the ip packet at p's offset, if it is for the host.  True: it was, and
// is dealt with (a full queue drops it, as any router's does).
bool ZHostNet::take(struct pbuf *p, int offset)
{
  uint8_t header[20];
  if((p == NULL) || (pbuf_copy_partial(p, header, 20, offset) != 20) || ((header[0] >> 4) != 4))
    return false;
  IPAddress ip = WiFi.localIP();
  for(int i = 0; i < 4; i++)
  {
    if(header[16 + i] != ip[i])
      return false;
  }
  int ihl = (header[0] & 0x0F) * 4;
  uint8_t port[2];
  if((header[9] == IP_PROTO_UDP)
  &&(pbuf_copy_partial(p, port, 2, offset + ihl + 2) == 2)
  &&(port[0] == 0)
  &&(port[1] == 68)) // the modem's own dhcp lease, which it must go on renewing
    return false;

  int len = (header[2] << 8) | header[3]; // without a short frame's padding
  uint8_t after = (tail + 1) % HOSTNET_QUEUE;
  if((len < 20) || (len > HOSTNET_MTU) || (len > p->tot_len - offset) || (after == head))
    return true;
#ifndef ZIMODEM_ESP32
  if(ESP.getFreeHeap() < HOSTNET_HEAP_KEPT)
    return true;
#endif
  struct pbuf *copy = pbuf_alloc(PBUF_RAW, len, PBUF_RAM);
  if(copy == NULL)
    return true;
  pbuf_copy_partial(p, copy->payload, len, offset);
  queue[tail] = copy;
  __sync_synchronize(); // the ESP32's callback is on another task
  tail = after;
  return true;
}

#ifdef ZIMODEM_ESP32
err_t ZHostNet::inputHook(struct pbuf *p, struct netif *inp)
{
  if(hostNet.take(p, 14)) // after the ethernet header
  {
    pbuf_free(p);
    return ERR_OK;
  }
  return hostNet.originalInput(p, inp);
}
#else
u8_t ZHostNet::rawInput(void *arg, struct raw_pcb *pcb, struct pbuf *p, const ip_addr_t *addr)
{
  if(!((ZHostNet *)arg)->take(p, 0))
    return 0;
  pbuf_free(p);
  return 1;
}
#endif

bool ZHostNet::start()
{
  stop();
  for(wifi = netif_list; wifi != NULL; wifi = wifi->next)
  {
    // Look for the WiFi station interface (usually "st" or "en")
    if((wifi->name[0] == 's' && wifi->name[1] == 't')
    || (wifi->name[0] == 'e' && wifi->name[1] == 'n'))
      break;
  }
  if(wifi == NULL)
    wifi = netif_default;
  if(pinSupport[pinDTR])
    lastDTR = digitalRead(pinDTR);
  if(wifi == NULL)
    return false;
#ifdef ZIMODEM_ESP32
  originalInput = wifi->input;
  wifi->input = inputHook;
#else
  static const uint8_t protocols[3] = {IP_PROTO_ICMP, IP_PROTO_TCP, IP_PROTO_UDP};
  for(int i = 0; i < 3; i++)
  {
    pcbs[i] = raw_new(protocols[i]);
    if(pcbs[i] != NULL)
      raw_recv(pcbs[i], rawInput, this);
  }
#endif
  return true;
}

void ZHostNet::stop()
{
#ifdef ZIMODEM_ESP32
  if((wifi != NULL) && (wifi->input == inputHook))
    wifi->input = originalInput;
#else
  for(int i = 0; i < 3; i++)
  {
    if(pcbs[i] != NULL)
      raw_remove(pcbs[i]);
    pcbs[i] = NULL;
  }
#endif
  wifi = NULL;
  for(struct pbuf *p = next(); p != NULL; p = next())
    pbuf_free(p);
}

struct pbuf *ZHostNet::next()
{
  if(head == tail)
    return NULL;
  __sync_synchronize();
  struct pbuf *p = queue[head];
  head = (head + 1) % HOSTNET_QUEUE;
  return p;
}

void ZHostNet::send(uint8_t *data, int len)
{
  if((wifi == NULL) || (wifi->output == NULL) || (len < 20) || (len > HOSTNET_MTU))
    return;
  struct pbuf *p = pbuf_alloc(PBUF_IP, len, PBUF_RAM);
  if(p == NULL)
    return;
  memcpy(p->payload, data, len);
  ip4_addr_t dest;
  IP4_ADDR(&dest, data[16], data[17], data[18], data[19]);
  wifi->output(wifi, p, &dest);
  pbuf_free(p); // sent or not: the driver holds a reference of its own while it needs it
}

bool ZHostNet::hungUp()
{
  if(!pinSupport[pinDTR])
    return false;
  int was = lastDTR;
  lastDTR = digitalRead(pinDTR);
  return (streamMode.getHangupType() == HANGUP_DTR)
      && (dtrInactive != dtrActive)
      && (was == dtrActive)
      && (lastDTR == dtrInactive);
}

#endif
