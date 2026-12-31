# Building with arduino-cli

A command-line build of Zimodem for a 4 MB ESP-12F (AI-Thinker or
"ESP8266MOD"), without the Arduino IDE. The toolchain is pinned in
`toolchain.env` (arduino-cli 1.5.1, ESP8266 core 2.7.4, the version the
README recommends) and installed under the repo in `.arduino15/`
(git-ignored); needs `curl`, `python3` and `git`.

```sh
scripts/setup-toolchain.sh   # arduino-cli + ESP8266 core 2.7.4 -> .arduino15/
scripts/build.sh             # -> build/zimodem.ino.bin, build/build-info.txt
scripts/cli.sh ...           # the pinned arduino-cli with this repo's config
```

`build.sh` defaults to the Generic ESP8266 Module at 160 MHz, DIO flash at
40 MHz, 4 MB with a 1 MB filesystem (`eesz=4M1M`, for SPIFFS). Override
with `FQBN=...`, e.g. `eesz=1M160` for a 1 MB ESP-01. Zimodem only enables
GPIO4/5 (RTS/CTS) and GPIO9-16 on modules with at least 4 MB of flash.

### The XH-C3F (ESP32-C3)

`MODULE=xhc3f` builds for the Sparkleiot XH-C3F, an ESP32-C3 module in the
ESP-12F's footprint (the frankless-wifi carrier takes either). It needs the
ESP32 core 2.0.17 (the README's), about 1.5-2 GB with its compilers:

```sh
scripts/setup-toolchain.sh esp32            # (esp8266 is the default)
MODULE=xhc3f scripts/build.sh               # -> build/zimodem.ino.merged.bin
```

ESP32C3 Dev Module at 160 MHz, DIO flash at 80 MHz, 4 MB, "Huge APP"
partitions (a 3 MB app without OTA, as AT&U is off, and 1 MB of SPIFFS),
USB CDC off so UART0 (RXD0/TXD0) is the modem's port. The image is four
parts: bootloader at 0x0, partition table at 0x8000, `boot_app0` at
0xe000, the app at 0x10000; `zimodem.ino.merged.bin` is all of them, to
flash at 0x0. IO9 held low across a reset (EN) starts the C3's boot loader;
IO8 must be high then. Through the C3's own USB (pads 19/20, IO18/19) or a
USB-serial adapter on RXD0/TXD0:

```sh
ESPTOOL="python3 $(ls -d .arduino15/packages/esp32/tools/esptool_py/*/esptool.py | tail -1)"
$ESPTOOL --chip esp32c3 --port /dev/ttyACM0 erase_flash
$ESPTOOL --chip esp32c3 --port /dev/ttyACM0 write_flash 0 build/zimodem.ino.merged.bin
```

Its boot loader talks at 115200, not the ESP8266's 74880.

## Flashing

Hold GPIO0 low across a reset to enter the boot loader (unless the adapter
does it from DTR/RTS). The first time, erase the old firmware so no stale
config or RF calibration is left:

```sh
ESPTOOL="python3 .arduino15/packages/esp8266/hardware/esp8266/2.7.4/tools/esptool/esptool.py"
$ESPTOOL --port /dev/ttyUSB0 read_flash 0 0x400000 stock-backup.bin  # optional
$ESPTOOL --port /dev/ttyUSB0 erase_flash
$ESPTOOL --port /dev/ttyUSB0 write_flash -fm dio 0 build/zimodem.ino.bin
```

The first boot formats SPIFFS (a pause), then shows `INITIALIZED` and
`READY` at the default 1200 baud.

## Over-the-air updates (AT&U)

**Off in the Frankless build** (`INCLUDE_FRANKLESS` on the ESP8266 turns
`INCLUDE_OTH_UPDATES` off, so `AT&U` answers `ERROR`): no update site
carries it, and Zimodem's own would install the stock firmware, without
the Frankless's flow control. dvi-feather-terminal's releases carry the
image (`modem/zimodem.bin`; its `scripts/build-zimodem.sh` builds it from
this branch). The rest of this section applies to builds with AT&U on.

Each build's version is `4.0.3-<BUILD_ID>` (ATI4, the banner), BUILD_ID
being the UTC build time as digits unless set. `scripts/update-site.sh`
builds and lays out an update site in `build/update-site` (`SITE_DIR=...`
for another directory, `NO_BUILD=1` to publish the last build), keeping
earlier images so you can roll back:

```sh
scripts/update-site.sh
scripts/serve-update-site.py            # port 8000, build/update-site (-p, -d)
```

Use `serve-update-site.py` rather than `python3 -m http.server`: that
sends the headers and the body separately, and firmware before the fix
(including stock Zimodem) checks the image's first byte before it has
arrived, so the update fails with ERROR (a broken pipe on the server).

On the modem (plain HTTP; the ESP8266 has too little RAM for HTTPS):

| Command | |
|---|---|
| `AT&U?` | show the update site (default Zimodem's, `http://www.zimmers.net/otherprojs`) |
| `AT&U"http://host:port/path"` | set it (then `AT&W` to keep it); `AT&U""` resets the default |
| `AT&U` | compare with `<site>/<stem>-latest-version.txt` (`build-info.txt`'s update_stem) |
| `AT&U6502` | install `<site>/<stem>-firmware-<latest>.bin` and restart |
| `AT&U=4.0.3-<id>` | install that version (roll back) |

`ATI12` (Frankless build) shows why the modem last restarted: the reset
reason, the exception and its addresses (decode `epc1` with
`xtensa-lx106-elf-addr2line -pfiaC -e build/zimodem.ino.elf` from the same
build), and whether boot mounted SPIFFS or formatted it and which config
file it read, and its length. Ask straight after the restart: a power
cycle replaces it.

`ATI13` (Frankless builds, both chips) answers with the module the build
is for, `esp12f` or `xhc3f` (`FRANKLESS_MODULE` in `zimodem.ino`), the
names the terminal's board header and its `ZIMODEM.ZMI` use; the
terminal's start-up asks it to know which module is fitted.

The update replaces only the program; saved settings (SPIFFS) stay. The
image is not signed: anyone who can type AT commands can install any image.

## Frankless / dvi-feather-terminal wiring

Header J8 (UART1, 3.3 V; pins 1-6: 3V3, GND, RTS, CTS, RX, TX):

| J8 | ESP-12F |
|---|---|
| 1 3V3 | VCC (and EN, through its pull-up) |
| 2 GND | GND |
| 3 RTS (GP23, out) | GPIO13 (U0CTS) |
| 4 CTS (GP22, in) | GPIO15 (U0RTS); 10 kOhm to GND, the boot strap |
| 5 RX (GP21, in) | TXD (GPIO1) |
| 6 TX (GP20, out) | RXD (GPIO3) |

and on header J1, the modem lines (the terminal sets S63=2 itself; by hand,
leave S63=0 until something drives DTR):

| J1 | ESP-12F | XH-C3F |
|---|---|---|
| 6 DCD (GP26, in) | GPIO14 (pad 5) | IO3 |
| 5 DTR (GP27, out) | GPIO12 (pad 6) | IO4 |
| 8 RST (GP24, open drain) | RST (pad 1), pull-up | EN, pull-up (+1 uF) |
| 7 BOOT (GP25, open drain) | GPIO0 (pad 18), pull-up | IO9, pull-up |

DCD is GPIO14 in the Frankless build (stock: GPIO2), the frankless-wifi
carrier's pad 5; GPIO14 was RI's, which is off (the Frankless build has no
RI or DSR). The build fixes these pins as it fixes CTS/RTS
(FIXED_MODEM_PINS): saved S47/S53/S55/S57 values are ignored and ATS47,
ATS53, ATS55 and ATS57 refuse other pins, so the module's wiring is the
build's and nothing has to set it. Until the carrier DCD was GPIO4: a
module wired so needs its wire moved to GPIO14. On the XH-C3F, J8's flow control goes to
IO5 (CTS, pad 7) and IO10 (RTS, pad 16), the same pads as GPIO13/15, and its
IO8 (pad 17) needs a pull-up. Add 100-470 uF at the module for the transmit
current peaks.

GPIO13 and GPIO15 are the UART's own CTS and RTS, so with RTS/CTS flow
control the UART stops sending within a byte by itself and Zimodem fills
its 128-byte TX FIFO instead of writing a byte at a time
(serout.ino serialHwFlowApply). It fills it to 127 bytes only: the core's
`availableForWrite()` is 128 less the FIFO's count, but `write()` takes 127
as full and spins without yielding, so a 128th byte while CTS was held
(the terminal's SET-UP open for a few seconds) ended in a soft watchdog
reset. The Frankless build fixes them there
(FRANKLESS_HW_FLOW, default 1): saved S49/S51 values are ignored, ATS49 and
ATS51 refuse other pins, and DSR (GPIO13 in stock Zimodem) is off. GPIO15
must be low when the module resets or it does not boot from flash:
carrier boards have the pull-down, a bare module needs it added.

The XH-C3F build fixes its CTS and RTS the same way (IO5 and IO10, routed
to UART0 through the GPIO matrix: any pins would do, these are the ESP-12F's
pads); the ESP32's UART driver does the hardware flow control
(serout.ino's uart_set_hw_flow_ctrl).

The earlier wiring (RTS GP23 -> GPIO5, CTS GP22 <- GPIO4, read and
driven in software) needs a build with `FRANKLESS_HW_FLOW=0
scripts/build.sh` (or `update-site.sh`); its pins are S49/S51 as in stock
Zimodem.

WiFi in the Frankless build (stock Zimodem is unchanged):

- Modem sleep off (`WIFI_NONE_SLEEP`): with it, an interactive session
  froze for 2-3 s at a time (missed packets, TCP retransmissions). Set
  before `WiFi.begin()` it did not always stick (after a rejoin the ping
  was 100-200 ms again), so `checkReconnect()` also puts it back once a
  second while connected. Under a full-speed stream pings still read
  100-200 ms: that is the 115200 serial line's queue, not sleep.
- `WiFi.persistent(false)`, from the start of `setup()` (boot's
  `loadConfig()` disconnects before the first `connectWifi()`): the SSID
  and password are Zimodem's own (ATW or AT+CONFIG, saved in
  `/zconfig_v2.txt`) and passed to every `WiFi.begin()`; the SDK no longer
  rewrites its copy in flash on each connect and disconnect, where a reset
  mid-write left a network the modem could not rejoin without a new ATW.
- Each join attempt gets 30 s (stock 10 s), and a lost network is retried
  every 30 s after the last attempt ended (stock: 60 s doubling to 30
  minutes). An attempt blocks the modem while it runs, so AT commands
  typed meanwhile wait.

## SLIP and PPP

The computer on the serial port shares the modem's address (`zhostnet`, used by
`zslipmode` and `zpppmode`). Packets for it are queued by lwIP's callback and
sent from `loop()`: the callback must not yield, which on the ESP8266 is a
panic. How they are caught differs: the ESP32 calls `netif->input`, which is
replaced; the ESP8266's driver (core 2.7.4) calls `ethernet_input()` directly,
so raw pcbs take them there. DHCP answers stay the modem's.

## LocalTalk

`zlocaltalkmode` (`INCLUDE_LOCALTALK`; it needs SLIP or PPP for `zhostnet`'s DTR)
passes LLAP frames between SLIP frames on the serial port and LToUDP packets,
four bytes of sender ID (from the MAC address) before each. Frames of its own ID
that come back are dropped. LLAP's RTS and CTS are the computer's to handle: they
have no place on a network.
Packets go into a queue of the mode's own as they come (8 KB, on the ESP32 16),
there from the stack's own callback (AsyncUDP; lwIP's on the ESP8266): the cores'
sockets keep six packets (five), and
AppleTalk answers in bursts of eight. A relay on the
wired side can send them to UDP port 1955 of the modem alone, as over WiFi
multicasts are slow, unacknowledged and wait for a beacon while any station
sleeps; while it is heard (a packet at least every 5 s, of the ID alone if
there is no frame) the multicasts are dropped. dvi-feather-terminal's
`tools/ltoudp.py relay` is one.
A router can do without the group in both directions. Every 2 s the modem sends
its ID alone to UDP port 1956, by broadcast until a router answers with 0 0 0 1 to
port 1955 of the modem; then frames go between the two addresses only, and others'
packets to port 1955 are dropped. After 5 s of silence the group is used again.
dvi-feather-terminal's `tools/router` is one. `build/host/host_modes-ESP32 PORT
127.0.0.2` (`scripts/test-host.sh` makes it) is a modem to try it with.

## Fast lines

`ATB` takes rates up to 4500000. The ESP8266 divides 80 MHz by a whole number:
1, 2, 2.5 and 4 Mbaud are exact, 921600, 1.5 and 3 Mbaud within 1.3%. With
RTS/CTS on the UART's own pins, a full receive buffer holds the host: the core's
interrupt emptied the FIFO whatever the buffer had, and lost the oldest bytes.
That part replaces the core's handler, and only with core 2.7.4, whose
structures it has.

## Tests on the build machine

`scripts/test-host.sh` runs these modes' code on the build machine (g++) against
a small fake of the core and lwIP; `build/host/host_modes-ESP8266 PORT` is a modem
on a TCP port for an emulator.
