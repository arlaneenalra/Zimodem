/*
   Copyright 2016-2026 Bo Zimmerman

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
//#define TCP_SND_BUF                     4 * TCP_MSS
#define ZIMODEM_VERSION "4.0.3"
// The version reported by ATI4/the banner and compared by AT&U. scripts/build.sh
// passes -DZIMODEM_BUILD_ID=<digits> (digits so that AT&U=<version> parses).
#define ZSTR2(x) #x
#define ZSTR(x) ZSTR2(x)
#ifdef ZIMODEM_BUILD_ID
# define ZIMODEM_FIRMWARE_VERSION ZIMODEM_VERSION "-" ZSTR(ZIMODEM_BUILD_ID)
#else
# define ZIMODEM_FIRMWARE_VERSION ZIMODEM_VERSION
#endif
const char compile_date[] = __DATE__ " " __TIME__;
#define DEFAULT_NO_DELAY true
#define null 0


#define INCLUDE_IRCC true
#define INCLUDE_SD_SHELL true  /* ESP32 only, requires SPI SD card interface */
#define INCLUDE_CBMMODEM true  // ESP32 only, 1650, 1660, 1670, and Pulse Dialing support
#define INCLUDE_PING true
#define INCLUDE_SSH true   // ESP32 only, adds SSH client
#define INCLUDE_HOSTCM true // requires sd shell
#define INCLUDE_FTP true
#define INCLUDE_COMET64 true // requires sd shell
#define INCLUDE_OTH_UPDATES true // comment out if you make incompatible firmware
#define INCLUDE_SLIP true
#define INCLUDE_PPP true
#define INCLUDE_LOCALTALK true // needs SLIP or PPP (zhostnet)
//#define SUPPORT_LED_PINS true // enable if you have the spare gpio pins and leds
//#define INCLUDE_CMDRX16 true // enable this if you are David or Kevin
#define INCLUDE_FRANKLESS true // ESP8266 on the Frankless's J8 (dvi-feather-terminal): 115200, RTS/CTS
//#define USE_DEVUPDATER true // only enable this if your name is Bo

// Figure out whether we are building for ESP8266 or ESP32
#if defined(ARDUINO_ESP32_DEV) || defined(ARDUINO_ARCH_ESP32)
# define ZIMODEM_ESP32
#elif defined(ARDUINO_ESP32S3_DEV) || defined(ARDUINO_ESP32C3_DEV)
# define ZIMODEM_ESP32
#elif defined(ESP32)
# define ZIMODEM_ESP32
#elif defined(ARDUINO_ESP320)
# define ZIMODEM_ESP32
#elif defined(ARDUINO_NANO32)
# define ZIMODEM_ESP32
#elif defined(ARDUINO_LoLin32)
# define ZIMODEM_ESP32
#elif defined(ARDUINO_ESPea32)
# define ZIMODEM_ESP32
#elif defined(ARDUINO_QUANTUM)
# define ZIMODEM_ESP32
#else
# define ZIMODEM_ESP8266
# undef INCLUDE_SSH
# undef INCLUDE_SD_SHELL
# undef INCLUDE_CBMMODEM
#endif

#if SUPPORT_LED_PINS
# ifdef GPIO_NUM_0
#   define DEFAULT_PIN_AA GPIO_NUM_35
#   define DEFAULT_PIN_HS GPIO_NUM_34
#   define DEFAULT_PIN_WIFI GPIO_NUM_26
# else
#   define DEFAULT_PIN_AA 35
#   define DEFAULT_PIN_HS 34
#   define DEFAULT_PIN_WIFI 26
# endif
# define DEFAULT_HS_BAUD 38400
# define DEFAULT_AA_ACTIVE LOW
# define DEFAULT_AA_INACTIVE HIGH
# define DEFAULT_HS_ACTIVE LOW
# define DEFAULT_HS_INACTIVE HIGH
# define DEFAULT_WIFI_ACTIVE LOW
# define DEFAULT_WIFI_INACTIVE HIGH
#endif

#define DEFAULT_BAUD_RATE 1200
#define DEFAULT_SERIAL_CONFIG SERIAL_8N1
#define RX_BUFFER_SIZE 4096
/*
 * Unused pins on WROOM32:
 * 2, 20, 21, 22.   36,39 (sensor)
 */

#ifdef ZIMODEM_ESP32
# define PIN_FACTORY_RESET GPIO_NUM_0
# define DEFAULT_FCT FCT_DISABLED
# if INCLUDE_CMDRX16                   /* Configuration for the Commander X16 I/O Card */
#  undef INCLUDE_SD_SHELL
#  undef DEFAULT_FCT
#  define DEFAULT_FCT FCT_RTSCTS
#  undef DEFAULT_BAUD_RATE
#  define DEFAULT_BAUD_RATE 115200
#  define DEFAULT_PIN_DCD GPIO_NUM_22
#  define DEFAULT_PIN_CTS GPIO_NUM_19
#  define DEFAULT_PIN_RTS GPIO_NUM_21
#  define DEFAULT_PIN_RI GPIO_NUM_18
#  define DEFAULT_PIN_DSR GPIO_NUM_23
#  define DEFAULT_PIN_DTR GPIO_NUM_25
//#  define DEFAULT_PIN_OPA 26
#  define DEFAULT_PIN_OPB GPIO_NUM_27
#  define DEFAULT_PIN_OTH GPIO_NUM_26 // stream/command mode flag
#  define DEFAULT_PIN_TXD GPIO_NUM_32
#  define DEFAULT_PIN_RXD GPIO_NUM_33
#  define DEFAULT_PIN_SND GPIO_NUM_4
# elif defined(ARDUINO_ESP32C3_DEV) && INCLUDE_FRANKLESS
   /* Sparkleiot XH-C3F (ESP32-C3, the ESP-12F's footprint) on the
    * frankless-wifi carrier, or wired as the ESP-12F: the pads the ESP-12F
    * build uses, under the C3's names. UART0 on RXD0/TXD0 (IO20/IO21, pads
    * 21/22); CTS IO5 (pad 7, from the terminal's RTS), RTS IO10 (pad 16, to
    * its CTS; the carrier's pull-down is harmless here), DCD IO3 (pad 5),
    * DTR IO4 (pad 6), through the GPIO matrix (serout.ino's
    * uart_set_pin). IO9 (pad 18) is the boot strap, IO8 and IO2 pulled up;
    * IO18/IO19 are the USB. RI, DSR, the sound and pulse pins: off (11,
    * the flash's, is never supported). */
#  define FRANKLESS_MODULE "xhc3f"   // ATI13: the module, as the terminal's board header names it
#  undef INCLUDE_SD_SHELL
#  undef PIN_FACTORY_RESET
#  undef DEFAULT_FCT
#  define DEFAULT_FCT FCT_RTSCTS
#  undef DEFAULT_BAUD_RATE
#  define DEFAULT_BAUD_RATE 115200   // the terminal's default
#  define FIXED_FLOW_PINS 1          // saved S49/S51 ignored, ATS49/ATS51 take no other pin
#  define FIXED_MODEM_PINS 1         // and S47/S53/S55/S57 (DCD/RI/DTR/DSR)
#  define DEFAULT_PIN_DCD GPIO_NUM_3
#  define DEFAULT_PIN_CTS GPIO_NUM_5
#  define DEFAULT_PIN_RTS GPIO_NUM_10
#  define DEFAULT_PIN_DTR GPIO_NUM_4
#  define DEFAULT_PIN_RI 11
#  define DEFAULT_PIN_DSR 11
#  define DEFAULT_PIN_SND 11
#  define DEFAULT_PIN_OTH 11
# elif defined(ARDUINO_ESP32C3_DEV)   /* Configuration for the Esp32C3 4MB Dev Board */
#  undef INCLUDE_SD_SHELL
#  undef PIN_FACTORY_RESET
#  define DEFAULT_PIN_DCD GPIO_NUM_8
#  define DEFAULT_PIN_CTS GPIO_NUM_3 // espdev rts pin
#  define DEFAULT_PIN_RTS GPIO_NUM_2 // espdev cts pin
#  define DEFAULT_PIN_RI GPIO_NUM_1
#  define DEFAULT_PIN_DSR GPIO_NUM_4
#  define DEFAULT_PIN_SND GPIO_NUM_6
#  define DEFAULT_PIN_OTH GPIO_NUM_7 // pulse pin
#  define DEFAULT_PIN_DTR GPIO_NUM_5
# elif defined(ARDUINO_ESP32S3_DEV) /* Configuration for the Esp32S3 16MB Dev Board */
#  define DEFAULT_PIN_DCD GPIO_NUM_5
#  define DEFAULT_PIN_CTS GPIO_NUM_18 // espdev rts pin
#  define DEFAULT_PIN_RTS GPIO_NUM_17 // espdev cts pin
#  define DEFAULT_PIN_RI GPIO_NUM_6
#  define DEFAULT_PIN_DSR GPIO_NUM_9
#  define DEFAULT_PIN_SND -1
#  define DEFAULT_PIN_OTH -1 // pulse pin
#  define DEFAULT_PIN_DTR GPIO_NUM_4
#  define DEFAULT_PIN_TXD GPIO_NUM_16
#  define DEFAULT_PIN_RXD GPIO_NUM_15
#  define DEFAULT_PIN_SD_CS GPIO_NUM_14
# else                                    /* Configuration for standard ESP32 4 & 8MB boards */
#  define DEFAULT_PIN_DCD GPIO_NUM_14
#  define DEFAULT_PIN_CTS GPIO_NUM_13
#  define DEFAULT_PIN_RTS GPIO_NUM_15 // unused?
#  define DEFAULT_PIN_RI GPIO_NUM_32
#  define DEFAULT_PIN_DSR GPIO_NUM_12
#  define DEFAULT_PIN_SND GPIO_NUM_25
#  define DEFAULT_PIN_OTH GPIO_NUM_4 // pulse pin
#  define DEFAULT_PIN_DTR GPIO_NUM_27
# endif
# define debugPrintf DBSerial.printf
# define SerialConfig uint32_t
# define UART_CONFIG_MASK 0x8000000
# define UART_NB_BIT_MASK      0B00001100 | UART_CONFIG_MASK
# define UART_NB_BIT_5         0B00000000 | UART_CONFIG_MASK
# define UART_NB_BIT_6         0B00000100 | UART_CONFIG_MASK
# define UART_NB_BIT_7         0B00001000 | UART_CONFIG_MASK
# define UART_NB_BIT_8         0B00001100 | UART_CONFIG_MASK
# define UART_PARITY_MASK      0B00000011
# define UART_PARITY_NONE      0B00000000
# define UART_NB_STOP_BIT_MASK 0B00110000
# define UART_NB_STOP_BIT_0    0B00000000
# define UART_NB_STOP_BIT_1    0B00010000
# define UART_NB_STOP_BIT_15   0B00100000
# define UART_NB_STOP_BIT_2    0B00110000
# define preEOLN(...)
//# define preEOLN serial.prints
# define echoEOLN(...) serial.prints(EOLN)
//# define echoEOLN serial.write
//# define HARD_DCD_HIGH 1
//# define HARD_DCD_LOW 1
#else  // ESP-8266, e.g. ESP-01, ESP-12E
# define DEFAULT_PIN_DSR 13
# define DEFAULT_PIN_DTR 12
# define DEFAULT_PIN_RI 14
# define DEFAULT_PIN_RTS 4
# define DEFAULT_PIN_CTS 5 // is 0 for ESP-01
# define DEFAULT_PIN_DCD 2
# define DEFAULT_PIN_OTH -1 // pulse pin
# define DEFAULT_FCT FCT_DISABLED
# if INCLUDE_FRANKLESS               /* ESP-12F on the Frankless's J8 header (dvi-feather-terminal) */
#  define FRANKLESS_MODULE "esp12f"  // ATI13: the module, as the terminal's board header names it
#  undef DEFAULT_FCT
#  define DEFAULT_FCT FCT_RTSCTS     // terminal RTS GP23 -> GPIO13 (U0CTS), GPIO15 (U0RTS) -> terminal CTS GP22
#  undef DEFAULT_BAUD_RATE
#  define DEFAULT_BAUD_RATE 115200   // the terminal's default
   /* DCD on GPIO14, the frankless-wifi carrier's (module pad 5, to J1.6
    * GP26), where an XH-C3F has its IO3: the same pad for both modules.
    * GPIO14 was RI's, which nothing wires: off (11, the flash's pin, is
    * never supported). DTR stays GPIO12 (pad 6). */
#  undef DEFAULT_PIN_DCD
#  define DEFAULT_PIN_DCD 14
#  undef DEFAULT_PIN_RI
#  define DEFAULT_PIN_RI 11
#  define FIXED_MODEM_PINS 1         // DCD/DTR/RI/DSR: saved pins ignored, ATS47/53/55/57 take no other
   /* FRANKLESS_HW_FLOW (default 1; scripts/build.sh FRANKLESS_HW_FLOW=0 for
    * the older wiring, CTS GPIO5 / RTS GPIO4 in software): CTS and RTS on
    * the UART's own pins, GPIO13 (U0CTS) and GPIO15 (U0RTS), fixed: saved
    * S49/S51 are ignored and ATS49/ATS51 take no other pin. The hardware
    * stops sending within the byte when CTS goes inactive, so the TX FIFO
    * is filled instead of written a byte at a time (serout.ino
    * serialHwFlowApply). */
#  ifndef FRANKLESS_HW_FLOW
#   define FRANKLESS_HW_FLOW 1
#  endif
#  if FRANKLESS_HW_FLOW
#   define FIXED_FLOW_PINS 1
#   undef DEFAULT_PIN_CTS
#   define DEFAULT_PIN_CTS 13
#   undef DEFAULT_PIN_RTS
#   define DEFAULT_PIN_RTS 15
#   undef DEFAULT_PIN_DSR
#   define DEFAULT_PIN_DSR 11        // the flash's, never supported: no DSR (it was on GPIO13)
#  endif
# endif
# define debugPrintf doNothing //Serial.printf
# define preEOLN(...)
# define echoEOLN(...) serial.prints(EOLN)
#endif

#if INCLUDE_FRANKLESS
/* No AT&U in the Frankless build: it is on no update site (Zimodem's would
 * install the stock firmware, without the Frankless's flow control; on an
 * ESP32 Zimodem's "guru2" image, built for another board).
 * dvi-feather-terminal's releases carry the image (modem/zimodem.bin). */
# undef INCLUDE_OTH_UPDATES
# define INCLUDE_OTH_UPDATES false
#endif

#if INCLUDE_OTH_UPDATES
/* AT&U update site: a base URL (set with AT&U"url", saved with AT&W) holding
 * UPDATE_FILE_STEM-latest-version.txt and UPDATE_FILE_STEM-firmware-<version>.bin
 * (scripts/update-site.sh writes them). */
# if USE_DEVUPDATER
#  define DEFAULT_UPDATE_URL "http://192.168.1.10:8080/otherprojs"
# else
#  define DEFAULT_UPDATE_URL "http://www.zimmers.net/otherprojs"
# endif
# if INCLUDE_CMDRX16
#  define UPDATE_FILE_STEM "x16"
# elif defined(ZIMODEM_ESP32)
#  define UPDATE_FILE_STEM "guru2"
# else
#  define UPDATE_FILE_STEM "c64net2"
# endif
#endif

# define DEFAULT_DCD_ACTIVE  LOW
# define DEFAULT_DCD_INACTIVE  HIGH
# define DEFAULT_CTS_ACTIVE  LOW
# define DEFAULT_CTS_INACTIVE  HIGH
# define DEFAULT_RTS_ACTIVE  LOW
# define DEFAULT_RTS_INACTIVE  HIGH
# define DEFAULT_RI_ACTIVE  LOW
# define DEFAULT_RI_INACTIVE  HIGH
# define DEFAULT_DSR_ACTIVE  LOW
# define DEFAULT_DSR_INACTIVE  HIGH
# define DEFAULT_DTR_ACTIVE  LOW
# define DEFAULT_DTR_INACTIVE  HIGH
# define DEFAULT_OTH_ACTIVE  LOW
# define DEFAULT_OTH_INACTIVE  HIGH

#define MAX_PIN_NO 50
#define INTERNAL_FLOW_CONTROL_DIV 380
#define MAX_BAUD_RATE 4500000 // ATB's: more than either chip's UART is specified for
#define DEFAULT_RECONNECT_DELAY 60000
#define MAX_RECONNECT_DELAY 1800000
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
  /* Frankless: rejoin the saved network every 30 s (counted from the end of
   * the last attempt) instead of backing off to 30 minutes, and give each
   * attempt 30 s, since an AP that is restarting, or its DHCP, can take
   * longer than 10 s and a cut-off attempt never got anywhere. */
# define FIXED_RECONNECT_DELAY 30000
# undef DEFAULT_RECONNECT_DELAY
# define DEFAULT_RECONNECT_DELAY FIXED_RECONNECT_DELAY
# define WIFI_CONNECT_TRIES 60 // x 500 ms
#else
# define WIFI_CONNECT_TRIES 20
#endif

class ZMode
{
  public:
    virtual void serialIncoming();
    virtual void loop();
};

#include "pet2asc.h"
#include "rt_clock.h"
#include "filelog.h"
#include "serout.h"
#include "connSettings.h"
#include "wificlientnode.h"
#include "stringstream.h"
#include "phonebook.h"
#include "wifiservernode.h"
#include "zstream.h"
#include "proto_http.h"
#include "proto_ftp.h"
#include "zconfigmode.h"
#include "zcommand.h"
#include "zprint.h"

#if INCLUDE_SD_SHELL
#  if INCLUDE_HOSTCM
#    include "zhostcmmode.h"
#  endif
#  if INCLUDE_FTP
#    include "zcomet64mode.h"
#  endif
#  include "proto_xmodem.h"
#  include "proto_zmodem.h"
#  include "proto_punter.h"
#  include "proto_kermit.h"
#  include "zbrowser.h"
#endif
#if INCLUDE_SLIP || INCLUDE_PPP
static ZSerial sserial;
#  include "zhostnet.h"
#endif
#if INCLUDE_SLIP
#  include "zslipmode.h"
#endif
#if INCLUDE_PPP
#  include "zpppmode.h"
#endif
#if INCLUDE_LOCALTALK
#  include "zlocaltalkmode.h"
#endif
#if INCLUDE_IRCC
#  include "zircmode.h"
#endif

static WiFiClientNode *conns = null;
static WiFiServerNode *servs = null;
static PhoneBookEntry *phonebook = null;
static bool pinSupport[MAX_PIN_NO];
static int pinCache[MAX_PIN_NO];
static String termType = DEFAULT_TERMTYPE;
static int termCols = DEFAULT_TERMCOLS; // AT&S"43=COLSxROWS": the SSH pty's size
static int termRows = DEFAULT_TERMROWS;
static String busyMsg = DEFAULT_BUSYMSG;
#if INCLUDE_OTH_UPDATES
static String updateUrl = DEFAULT_UPDATE_URL;
#endif
static bool debugUart = false;

static OpModes altOpMode = OPMODE_NONE;
static ZMode *currMode = null;
static ZStream streamMode;
static ZCommand commandMode;
static ZPrint printMode;
static ZConfig configMode;
static RealTimeClock zclock(0);
#if INCLUDE_SD_SHELL
#  if INCLUDE_HOSTCM
     static ZHostCMMode hostcmMode;
#  endif
#  if INCLUDE_FTP
     static ZComet64Mode comet64Mode;
#  endif
   static ZBrowser browseMode;
#endif
#if INCLUDE_SLIP
   static ZSLIPMode slipMode;
#endif
#if INCLUDE_PPP
   static ZPPPMode pppMode;
#endif
#if INCLUDE_LOCALTALK
   static ZLocalTalkMode localTalkMode;
#endif
#if INCLUDE_IRCC
   static ZIRCMode ircMode;
#endif

enum BaudState
{
  BS_NORMAL,
  BS_SWITCH_TEMP_NEXT,
  BS_SWITCHED_TEMP,
  BS_SWITCH_NORMAL_NEXT
};

static String wifiSSI;
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
/* What this boot found, for ATI12 (with the reset reason): whether SPIFFS
 * mounted or had to be formatted, and which config file was read and how
 * long it was. Lost WiFi settings after a crash show here. */
static bool bootSpiffsFormatted = false;
static const char *bootConfigFile = "none";
static int bootConfigLen = -1;
#endif
static String wifiPW;
static String hostname;
static IPAddress *staticIP = null;
static IPAddress *staticDNS = null;
static IPAddress *staticGW = null;
static IPAddress *staticSN = null;
static unsigned long lastConnectAttempt = 0;
static unsigned long nextReconnectDelay = 0; // zero means don't attempt reconnects
static SerialConfig serialConfig = DEFAULT_SERIAL_CONFIG;
static int baudRate=DEFAULT_BAUD_RATE;
static int dequeSize=1+(DEFAULT_BAUD_RATE/INTERNAL_FLOW_CONTROL_DIV);
static BaudState baudState = BS_NORMAL; 
static unsigned long resetPushTimer=0;
static int tempBaud = -1; // -1 do nothing
static unsigned int plussesInARow = 0;
static unsigned long lastInputTimeMs = 0;
static int dcdStatus = DEFAULT_DCD_INACTIVE;
static int pinDCD = DEFAULT_PIN_DCD;
static int pinCTS = DEFAULT_PIN_CTS;
static int pinRTS = DEFAULT_PIN_RTS;
static int pinDSR = DEFAULT_PIN_DSR;
static int pinDTR = DEFAULT_PIN_DTR;
static int pinOTH = DEFAULT_PIN_OTH;
static int pinRI = DEFAULT_PIN_RI;
static int dcdActive = DEFAULT_DCD_ACTIVE;
static int dcdInactive = DEFAULT_DCD_INACTIVE;
static int ctsActive = DEFAULT_CTS_ACTIVE;
static int ctsInactive = DEFAULT_CTS_INACTIVE;
static int rtsActive = DEFAULT_RTS_ACTIVE;
static int rtsInactive = DEFAULT_RTS_INACTIVE;
static int riActive = DEFAULT_RI_ACTIVE;
static int riInactive = DEFAULT_RI_INACTIVE;
static int dtrActive = DEFAULT_DTR_ACTIVE;
static int dtrInactive = DEFAULT_DTR_INACTIVE;
static int dsrActive = DEFAULT_DSR_ACTIVE;
static int dsrInactive = DEFAULT_DSR_INACTIVE;
static int othActive = DEFAULT_OTH_ACTIVE;
static int othInactive = DEFAULT_OTH_INACTIVE;

static int getDefaultCtsPin()
{
  return DEFAULT_PIN_CTS;
}

static void doNothing(const char* format, ...) 
{
}

static void s_pinWrite(uint8_t pinNo, uint8_t value)
{
  if(pinSupport[pinNo])
  {
    pinCache[pinNo] = value;
    digitalWrite(pinNo, value);
  }
}

static void setHostName(const char *hname)
{
#ifdef ZIMODEM_ESP32
  #ifdef TCPIP_ADAPTER_IF_STA
      tcpip_adapter_set_hostname(TCPIP_ADAPTER_IF_STA, hname);
  #else
      WiFi.setHostname(hname);
  #endif
#else
      WiFi.hostname(hname);
#endif
}

static void setNewStaticIPs(IPAddress *ip, IPAddress *dns, IPAddress *gateWay, IPAddress *subNet)
{
  if(staticIP != null)
    free(staticIP);
  staticIP = ip;
  if(staticDNS != null)
    free(staticDNS);
  staticDNS = dns;
  if(staticGW != null)
    free(staticGW);
  staticGW = gateWay;
  if(staticSN != null)
    free(staticSN);
  staticSN = subNet;
}

static bool connectWifi(const char* ssid, const char* password, IPAddress *ip, IPAddress *dns, IPAddress *gateWay, IPAddress *subNet)
{
  while(WiFi.status() == WL_CONNECTED)
  {
    WiFi.disconnect();
    delay(100);
    yield();
  }
#ifndef ZIMODEM_ESP32
  if(hostname.length() > 0)
    setHostName(hostname.c_str());
#endif
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
  // The SSID and password live in Zimodem's own config file (AT&W) and are
  // passed to every WiFi.begin(); persistent mode only made the SDK rewrite
  // its own copy in flash on each begin() and disconnect(), where a reset
  // or brownout mid-write left a network it could no longer join.
  WiFi.persistent(false);
#endif
  WiFi.mode(WIFI_STA);
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
  // The ESP8266 defaults to modem sleep: the radio dozes between the AP's
  // beacons, and a missed packet waits out a TCP retransmission (1-3 s
  // stalls in an interactive session). Mains powered: stay awake.
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
#endif
  if((ip != null)&&(gateWay != null)&&(dns != null)&&(subNet!=null))
  {
    if(!WiFi.config(*ip,*gateWay,*subNet,*dns))
      return false;
  }
  WiFi.begin(ssid, password);
#if defined(ARDUINO_MAKERGO_C3_SUPERMINI) || defined(ARDUINO_NOLOGO_ESP32C3_SUPER_MINI)
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  if(hostname.length() > 0)
    setHostName(hostname.c_str());
  bool amConnected = (WiFi.status() == WL_CONNECTED) && (strcmp(WiFi.localIP().toString().c_str(), "0.0.0.0")!=0);
  int WiFiCounter = 0;
  while ((!amConnected) && (WiFiCounter < WIFI_CONNECT_TRIES))
  {
    WiFiCounter++;
    if(!amConnected)
      delay(500);
    amConnected = (WiFi.status() == WL_CONNECTED) && (strcmp(WiFi.localIP().toString().c_str(), "0.0.0.0")!=0);
  }
  lastConnectAttempt = millis();
  if(lastConnectAttempt == 0)  // it IS possible for millis() to be 0, but we need to ignore it.
    lastConnectAttempt = 1; // 0 is a special case, so skip it

  if(!amConnected)
  {
    nextReconnectDelay = 0; // assume no retry is desired.. let the caller set it up, as it could be bad PW
    WiFi.disconnect();
  }
  else
    nextReconnectDelay = DEFAULT_RECONNECT_DELAY; // if connected, we always want to try reconns in the future

#if SUPPORT_LED_PINS
  s_pinWrite(DEFAULT_PIN_WIFI,(WiFi.status() == WL_CONNECTED)?DEFAULT_WIFI_ACTIVE:DEFAULT_WIFI_INACTIVE);
#endif
  if(WiFi.status() == WL_CONNECTED)
    debugPrintf("Connected to %s with IP %s.\r\n",ssid,WiFi.localIP().toString().c_str());
  return (WiFi.status() == WL_CONNECTED);
}

static void checkBaudChange()
{
  switch(baudState)
  {
    case BS_SWITCH_TEMP_NEXT:
      changeBaudRate(tempBaud);
      baudState = BS_SWITCHED_TEMP;
      break;
    case BS_SWITCH_NORMAL_NEXT:
      changeBaudRate(baudRate);
      baudState = BS_NORMAL;
      break;
    default:
      break;
  }
}

static void changeBaudRate(int baudRate)
{
  flushSerial(); // blocking, but very very necessary
  delay(500); // give the client half a sec to catch up
  logPrintfln("Baud change to %d.",baudRate);
  dequeSize=1+(baudRate/INTERNAL_FLOW_CONTROL_DIV);
  debugPrintf("Baud %d, Deque constant now: %d\r\n",baudRate,dequeSize);
#ifdef ZIMODEM_ESP32
  HWSerial.updateBaudRate(baudRate);
#else
  HWSerial.begin(baudRate, serialConfig);  //Change baud rate
  serialNearestRate(baudRate);
  serialHwFlowApply(); // begin() cleared the UART's flow control bits
#endif
#if SUPPORT_LED_PINS
  s_pinWrite(DEFAULT_PIN_HS,(baudRate>=DEFAULT_HS_BAUD)?DEFAULT_HS_ACTIVE:DEFAULT_HS_INACTIVE);
#endif  
}

static void changeSerialConfig(SerialConfig conf)
{
  flushSerial(); // blocking, but very very necessary
  delay(500); // give the client half a sec to catch up
  debugPrintf("Config changing to %dbps, %d.\r\n",baudRate,(int)conf);
  dequeSize=1+(baudRate/INTERNAL_FLOW_CONTROL_DIV);
  debugPrintf("Deque constant now: %d\r\n",dequeSize);
# ifdef DEFAULT_PIN_RXD
    debugPrintf("Using BPS %d, RXD %d, TXD %d\r\n",baudRate,DEFAULT_PIN_RXD, DEFAULT_PIN_TXD);
    HWSerial.begin(baudRate, conf, DEFAULT_PIN_RXD, DEFAULT_PIN_TXD);
# else
    HWSerial.begin(baudRate, conf);  //Change baud rate
# endif
  serialNearestRate(baudRate);
  serialHwFlowApply(); // begin() cleared the UART's flow control bits
  debugPrintf("Config changed.\r\n");
}

static int checkOpenConnections()
{
  int num=WiFiClientNode::getNumOpenWiFiConnections();
  if(num == 0)
  {
    if((dcdStatus == dcdActive)
    &&(dcdStatus != dcdInactive))
    {
      dcdStatus = dcdInactive;
      s_pinWrite(pinDCD,dcdStatus);
      if(baudState == BS_SWITCHED_TEMP)
        baudState = BS_SWITCH_NORMAL_NEXT;
      if(currMode == &commandMode)
        clearSerialOutBuffer();
    }
  }
  else
  {
    if((dcdStatus == dcdInactive)
    &&(dcdStatus != dcdActive))
    {
      dcdStatus = dcdActive;
      s_pinWrite(pinDCD,dcdStatus);
      if((tempBaud > 0) && (baudState == BS_NORMAL))
        baudState = BS_SWITCH_TEMP_NEXT;
    }
  }
  return num;
}

static int processPlusPlusPlus(uint8_t c)
{
  if(c<0)
    return 0;
  int plusOut = 0;
  if(c == commandMode.EC)
  {
    bool timeout = (millis()-lastInputTimeMs)>900;
    if(plussesInARow==0)
    {
      if(timeout)
         plussesInARow=1; // it begins!
      // else got a +, but too quick after last char, so keep at 0
    }
    else
    if(!timeout) // quick PLUS
    {
      if(plussesInARow<3)
        plussesInARow++;
      else
      {
        plusOut = plussesInARow; // sur-plus, so reject
        plussesInARow=0; // spamming plusses clears!
      }
    }
    else // plus long after timeout
    {
      plusOut = plussesInARow;
      plussesInARow=1;
    }
  }
  else
  if(plussesInARow>0)
  {
      plusOut = plussesInARow;
      plussesInARow=0;
  }
  lastInputTimeMs = millis();
  return plusOut;
}

static bool checkPlusPlusPlusEscape()
{
  if((plussesInARow == 3) && ((millis()-lastInputTimeMs)>900))
  {
    plussesInARow = 0;
    return true;
  }
  return false;
}

#if INCLUDE_FRANKLESS && INCLUDE_SSH
/* loop() runs SSH's key exchange (and rekeys) in libssh2 and mbedTLS, deep
 * under the stream mode: more than the core's 8 KB loop task stack. Here,
 * after the headers: arduino-cli puts its prototypes before the first
 * function. */
SET_LOOP_TASK_STACK_SIZE(16 * 1024);
#endif

void setup() 
{
  for(int i=0;i<MAX_PIN_NO;i++)
    pinSupport[i]=false;
#ifdef ZIMODEM_ESP32
  DBSerial.begin(115200); //the debug port
  DBSerial.setDebugOutput(true);
# if defined(ARDUINO_ESP32C3_DEV)
    // GPIO0-10 and the USB pair 18/19; 11-17 are the flash's, 20/21 UART0's
    for(int i=0;i<=10;i++)
      pinSupport[i]=true;
    pinSupport[18]=true;
    pinSupport[19]=true;
# elif defined(ARDUINO_ESP32S3_DEV)
    for(int i=1;i<=21;i++)
      pinSupport[i]=true;

    // 35,36,37 are PSRAM
    for(int i=38;i<=42;i++)
      pinSupport[i]=true;

    for(int i=45;i<=48;i++)
      pinSupport[i]=true;
  # else
   pinSupport[2]=true;
   pinSupport[4]=true;
   pinSupport[5]=true;
   for(int i=12;i<=23;i++)
     pinSupport[i]=true;
   for(int i=25;i<=27;i++)
     pinSupport[i]=true;
   for(int i=32;i<=36;i++)
     pinSupport[i]=true;
   pinSupport[39]=true;
# endif
#else
  pinSupport[0]=true;
  pinSupport[2]=true;
  if((ESP.getFlashChipRealSize()/1024)>=4096) // assume this is a strykelink/esp12e
  {
    pinSupport[4]=true;
    pinSupport[5]=true;
    for(int i=9;i<=16;i++)
      pinSupport[i]=true;
    pinSupport[11]=false;
  }
#endif
#ifdef DEFAULT_PIN_OPB
  static bool OPB_stat=0;
  pinMode(DEFAULT_PIN_OPB, INPUT);
  OPB_stat=digitalRead(DEFAULT_PIN_OPB);
#endif

  debugPrintf("Zimodem %s firmware starting initialization\r\n",ZIMODEM_VERSION);
  initSDShell();
  currMode = &commandMode;
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
  // Before anything here touches WiFi: loadConfig's disconnect() runs
  // before connectWifi(), and in the default persistent mode it would
  // rewrite the SDK's flash copy of the network.
  WiFi.persistent(false);
#endif
  if(!SPIFFS.begin())
  {
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
    bootSpiffsFormatted = true;
#endif
    SPIFFS.format();
    SPIFFS.begin();
    debugPrintf("SPIFFS Formatted.\r\n");
  }
#ifdef ZIMODEM_ESP32
  HWSerial.setRxBufferSize(RX_BUFFER_SIZE); // refused once it has begun: it stayed 256 bytes
#endif
# ifdef DEFAULT_PIN_RXD
    debugPrintf("Using BPS %d, RXD %d, TXD %d\r\n",DEFAULT_BAUD_RATE,DEFAULT_PIN_RXD, DEFAULT_PIN_TXD);
    HWSerial.begin(DEFAULT_BAUD_RATE, DEFAULT_SERIAL_CONFIG, DEFAULT_PIN_RXD, DEFAULT_PIN_TXD);
# else
    HWSerial.begin(DEFAULT_BAUD_RATE, DEFAULT_SERIAL_CONFIG);  //Start Serial
# endif
#ifdef ZIMODEM_ESP32
  // The interrupt well before RTS goes inactive (CUTOFF, serout.ino): at the
  // core's 120 of 128 bytes each burst held the host until the timeout.
  HWSerial.setRxFIFOFull(64);
#else
  HWSerial.setRxBufferSize(RX_BUFFER_SIZE);
#endif
  commandMode.loadConfig();
  PhoneBookEntry::loadPhonebook();
  dcdStatus = dcdInactive;
  s_pinWrite(pinDCD,dcdStatus);
  flushSerial();
#if SUPPORT_LED_PINS
  s_pinWrite(DEFAULT_PIN_WIFI,(WiFi.status() == WL_CONNECTED)?DEFAULT_WIFI_ACTIVE:DEFAULT_WIFI_INACTIVE);
  s_pinWrite(DEFAULT_PIN_HS,(baudRate>=DEFAULT_HS_BAUD)?DEFAULT_HS_ACTIVE:DEFAULT_HS_INACTIVE);
#endif
}

void checkReconnect()
{
#if INCLUDE_FRANKLESS && !defined(ZIMODEM_ESP32)
  // Setting WIFI_NONE_SLEEP before WiFi.begin() (connectWifi) did not stick:
  // after a (re)association the SDK can be back in modem sleep (ping 100-200
  // ms, the session stalling). Check once a second while connected.
  static unsigned long nextSleepCheck = 0;
  if((long)(millis() - nextSleepCheck) >= 0)
  {
    nextSleepCheck = millis() + 1000;
    if((WiFi.status() == WL_CONNECTED)
    &&(WiFi.getSleepMode() != WIFI_NONE_SLEEP))
      WiFi.setSleepMode(WIFI_NONE_SLEEP);
  }
#endif
  if((WiFi.status() != WL_CONNECTED)
  &&(nextReconnectDelay>0)
  &&(lastConnectAttempt>0)
  &&(wifiSSI.length()>0))
  {
     unsigned long now=millis();
     if(lastConnectAttempt > now)
       lastConnectAttempt=1;
     if(now > lastConnectAttempt + nextReconnectDelay)
     {
        debugPrintf("Attempting Reconnect to %s\r\n",wifiSSI.c_str());
        unsigned long oldReconnectDelay = nextReconnectDelay;
        if(!connectWifi(wifiSSI.c_str(),wifiPW.c_str(),staticIP,staticDNS,staticGW,staticSN))
          debugPrintf("Unable to reconnect to %s.\r\n",wifiSSI.c_str());
#ifdef FIXED_RECONNECT_DELAY
        (void)oldReconnectDelay;
        nextReconnectDelay = FIXED_RECONNECT_DELAY;
#else
        nextReconnectDelay = oldReconnectDelay * 2;
        if(nextReconnectDelay > MAX_RECONNECT_DELAY)
          nextReconnectDelay = DEFAULT_RECONNECT_DELAY;
#endif
     }
  }
}

void checkFactoryReset()
{
#if defined(ZIMODEM_ESP32) && defined(PIN_FACTORY_RESET)
    if(!digitalRead(PIN_FACTORY_RESET))
    {
      if(resetPushTimer != 1)
      {
        if(resetPushTimer==0)
        {
          resetPushTimer=millis();
          if(resetPushTimer==1)
            resetPushTimer++;
        }
        else
        if((millis() - resetPushTimer) > 5000)
        {
          SPIFFS.remove(CONFIG_FILE);
          SPIFFS.remove(CONFIG_FILE_OLD);
          SPIFFS.remove("/zphonebook.txt");
          SPIFFS.remove("/zlisteners.txt");
          SPIFFS.remove("/znick.txt");
          PhoneBookEntry::clearPhonebook();
          SPIFFS.end();
          SPIFFS.format();
          SPIFFS.begin();
          PhoneBookEntry::clearPhonebook();
          if(WiFi.status() == WL_CONNECTED)
            WiFi.disconnect();
          baudRate = DEFAULT_BAUD_RATE;
          commandMode.loadConfig();
          PhoneBookEntry::loadPhonebook();
          dcdStatus = dcdInactive;
          s_pinWrite(pinDCD,dcdStatus);
          wifiSSI="";
          wifiPW="";
          hostname="";
          staticIP = null;
          staticDNS = null;
          staticGW = null;
          staticSN = null;
          delay(500);
          zclock.reset();
          commandMode.reset();
          resetPushTimer=1;
        }
      }
    }
    else
    if(resetPushTimer != 0)
      resetPushTimer=0;
#endif
}

void loop() 
{
  checkFactoryReset();
  checkReconnect();
  serialRxResume();
  if(HWSerial.available())
  {
    currMode->serialIncoming();
  }
  currMode->loop();
  zclock.tick();
}
