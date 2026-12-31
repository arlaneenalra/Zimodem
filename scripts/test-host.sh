#!/usr/bin/env bash
# The PPP, SLIP and LocalTalk modes' checks, on this machine (g++ with its sanitizers):
# test/host_modes.cpp, as the ESP8266 and as the ESP32 have them (char is
# unsigned on both).
set -euo pipefail
cd "$(dirname "$0")/.."
out="${BUILD_DIR:-build}/host"
mkdir -p "$out/lwip"
for h in netif pbuf ip raw udp; do : > "$out/lwip/$h.h"; done
: > "$out/WiFiUdp.h"
: > "$out/AsyncUDP.h"
for m in ESP8266 ESP32; do
  g++ -std=gnu++17 -funsigned-char -g -Wall -Wno-unused-function -Wno-write-strings -fsanitize=address,undefined \
    -fno-sanitize-recover=undefined -I"$out" -D"ZIMODEM_$m" -o "$out/host_modes-$m" test/host_modes.cpp
  echo "$m: $("$out/host_modes-$m")"
done
