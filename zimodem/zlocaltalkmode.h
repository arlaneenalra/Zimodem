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
#include <WiFiUdp.h>

#define LTOUDP_PORT 1954
#define LLAP_MAX 603 // a frame, without its check bytes
#define LT_RELAY_PORT 1955 // a relay's, to this modem alone (dvi-feather-terminal's tools/ltoudp.py)
#define LT_RELAY_MS 5000   // it says something every 2 s, frames or not

/**
 * LocalTalk for the host computer on the serial port, carried as LToUDP: each
 * frame a UDP packet to the multicast group 239.192.76.84, after four bytes that
 * tell its sender, as emulators and routers to EtherTalk have it.  On the serial
 * port the frames are SLIP's: LLAP's three bytes (to, from, type) and the data.
 * What comes from the network is read at once into a queue of our own, as the
 * stacks keep few packets (the ESP32's six) and AppleTalk answers in bursts of
 * eight.
 * Multicasts are slow and unacknowledged over WiFi, and wait for a beacon while
 * any station of the network sleeps.  A relay on the wired side may send all of
 * the group's packets to LT_RELAY_PORT here instead: while it is heard, the
 * multicasts are dropped.
 * A frame of the one byte 0 from the host ends the mode, as dropping DTR does.
 */
class ZLocalTalkMode: public ZMode
{
private:
  WiFiUDP udp;
  WiFiUDP relay;
  uint8_t *queue = NULL; // frames for the host, each after its length (2 bytes)
  int queueSize = 0;
  int queueIn = 0;
  int queueUsed = 0;
  bool relayed = false;
  unsigned long relayHeard = 0;
  bool escaped = false;
  bool tooLong = false;
  int len = 0;
  uint8_t id[4]; // ours, to know our own packets by
  uint8_t frame[LLAP_MAX];
  void switchBackToCommandMode();
  void sendFrame();
  void put(uint8_t c);
  void receive(WiFiUDP &from, bool isRelay);
  void queueByte(uint8_t c);
  uint8_t unqueueByte();

public:
  bool switchTo(); // false: no network
  void serialIncoming();
  void loop();
};

#endif /* INCLUDE_LOCALTALK */
