#ifndef ZIMODEM_ZHOSTNET_H
#define ZIMODEM_ZHOSTNET_H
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
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/ip.h"
#include "lwip/raw.h"

#define HOSTNET_MTU 1500
#define HOSTNET_QUEUE 8
#define HOSTNET_HEAP_KEPT 8192 // the ESP8266 has little, and its WiFi needs some

/**
 * The network side of the SLIP and PPP modes: the host computer on the serial
 * port shares the modem's own ip address.  Packets for that address are taken
 * from the stack and queued, and the mode's loop() sends them to the host:
 * the stack's callback must not yield (on the ESP8266 that is a panic) nor
 * wait for the serial port.
 */
class ZHostNet
{
private:
  struct netif *wifi = NULL;
  struct pbuf *queue[HOSTNET_QUEUE];
  volatile uint8_t head = 0; // moved by loop()
  volatile uint8_t tail = 0; // moved by the stack's callback
  int lastDTR = 0;
#ifdef ZIMODEM_ESP32
  netif_input_fn originalInput = NULL;
  static err_t inputHook(struct pbuf *p, struct netif *inp);
#else
  // The ESP8266's driver calls ethernet_input() itself, never netif->input:
  // raw pcbs see the packets instead, before the stack's own protocols do.
  struct raw_pcb *pcbs[3] = {NULL, NULL, NULL};
  static u8_t rawInput(void *arg, struct raw_pcb *pcb, struct pbuf *p, const ip_addr_t *addr);
#endif
  bool take(struct pbuf *p, int offset);

public:
  bool start();
  void stop();
  struct pbuf *next();               // a packet for the host (pbuf_free it), or NULL
  void send(uint8_t *data, int len); // a packet from the host
  bool hungUp();                     // the host dropped DTR, and ATS63=2 has that hang up
};

static ZHostNet hostNet;

#endif
