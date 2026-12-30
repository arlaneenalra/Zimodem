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

#include <cstring>

static void serialDirectWrite(uint8_t c)
{
  HWSerial.write(c);
  if(serialDelayMs > 0)
    delay(serialDelayMs);
  logSerialOut(c);
}

static void hwSerialFlush()
{
#ifdef ZIMODEM_ESP8266
  HWSerial.flush();
#endif
}

/* The ESP8266's UART divides 80 MHz by a whole number, and the core rounds that
 * down: 3000000 came out 2.6% fast. The nearest is within 1.3% of every rate up
 * to 4500000. */
static void serialNearestRate(int baud)
{
#ifdef ZIMODEM_ESP8266
  if(baud > 0)
    USD(0) = (ESP8266_CLOCK + baud / 2) / baud;
#endif
}

/* ESP8266 hardware flow control. UART0's own CTS and RTS are only on
 * GPIO13 (U0CTS) and GPIO15 (U0RTS), pin function 4, so it is used when the
 * pins are set there (S49=13, S51=15) with RTS/CTS flow control; any other
 * pins keep the software CTS (one byte into an empty FIFO at a time, so it
 * can stop within a byte). With the hardware's CTS the TX FIFO may be
 * filled: the UART itself stops within the byte when CTS goes inactive.
 * HWSerial.begin() rewrites both UART config registers, so a baud or format
 * change calls this again. */
#ifdef ZIMODEM_ESP8266
# define HW_FLOW_PIN_CTS 13
# define HW_FLOW_PIN_RTS 15
# define HW_FLOW_RX_THRESHOLD 100 // of the 128-byte RX FIFO; the core's ISR empties it at 16
#endif

/* The core's ISR empties the RX FIFO whether its buffer has room or not, writing
 * over the oldest bytes, so the UART's RTS never held the host while the sketch
 * was busy sending: a fast line lost data. This one goes before it: with the
 * buffer nearly full it leaves the FIFO alone, which fills, and the UART's RTS
 * goes inactive; serialRxResume() (loop) turns it on again. It needs the core's
 * own structures (cores/esp8266/uart.cpp), so only with the version they are
 * from; others keep the core's ISR. */
#if defined(ZIMODEM_ESP8266) && defined(ARDUINO_ESP8266_RELEASE_2_7_4)
# define HW_FLOW_RX_HOLD 1
# define HW_FLOW_RX_ROOM 160 // more than the FIFO holds
struct CoreRxBuffer
{
  size_t size;
  size_t rpos;
  size_t wpos;
  uint8_t *buffer;
};
struct CoreUart
{
  int uart_nr;
  int baud_rate;
  bool rx_enabled;
  bool tx_enabled;
  bool rx_overrun;
  bool rx_error;
  uint8_t rx_pin;
  uint8_t tx_pin;
  CoreRxBuffer *rx_buffer;
};
struct SerialUart : public HardwareSerial // to its protected member
{
  static CoreUart *of(HardwareSerial &s) { return (CoreUart *)(s.*(&SerialUart::_uart)); }
};
extern "C" void uart_isr(void *arg);
static volatile bool rxHeld = false;

static inline size_t ICACHE_RAM_ATTR rxBufferRoom(const CoreRxBuffer *b)
{
  size_t r = b->rpos, w = b->wpos;
  return (w >= r) ? b->size - (w - r) : r - w;
}

static void ICACHE_RAM_ATTR serialRxIsr(void *arg)
{
  uint32_t status = USIS(0);
  if((status & (1 << UIFF)) && (rxBufferRoom(((CoreUart *)arg)->rx_buffer) < HW_FLOW_RX_ROOM))
  {
    USIE(0) &= ~(1 << UIFF);
    USIC(0) = status;
    rxHeld = true;
    return;
  }
  uart_isr(arg);
}
#endif

static void serialRxResume()
{
#if HW_FLOW_RX_HOLD
  if(rxHeld)
  {
    CoreUart *u = SerialUart::of(HWSerial);
    if((u != NULL) && (rxBufferRoom(u->rx_buffer) >= u->rx_buffer->size / 2))
    {
      ETS_UART_INTR_DISABLE();
      rxHeld = false;
      USIE(0) |= (1 << UIFF); // at once, if the FIFO has enough
      ETS_UART_INTR_ENABLE();
    }
  }
#endif
}

static void serialHwFlowApply()
{
#ifdef ZIMODEM_ESP8266
  bool rtscts = (hwFlowType == FCT_RTSCTS);
  bool tx = rtscts && (pinCTS == HW_FLOW_PIN_CTS) && pinSupport[HW_FLOW_PIN_CTS];
  bool rx = rtscts && (pinRTS == HW_FLOW_PIN_RTS) && pinSupport[HW_FLOW_PIN_RTS];
  if(tx || rx)
  {
    // the pins are the UART's now
    if(pinDSR == HW_FLOW_PIN_CTS || pinDSR == HW_FLOW_PIN_RTS)
      pinDSR = 11; // never supported: no DSR
    if(pinDTR == HW_FLOW_PIN_CTS || pinDTR == HW_FLOW_PIN_RTS)
      pinDTR = 11;
    if(pinRI == HW_FLOW_PIN_CTS || pinRI == HW_FLOW_PIN_RTS)
      pinRI = 11;
    if(pinDCD == HW_FLOW_PIN_CTS || pinDCD == HW_FLOW_PIN_RTS)
      pinDCD = 11;
  }
  if(tx)
  {
    pinMode(HW_FLOW_PIN_CTS, FUNCTION_4);
    // the core turns the pull-up on (for a swapped RX): undriven, as when
    // the terminal's flow control is off, CTS must read active (low)
    GPF(HW_FLOW_PIN_CTS) &= ~(1 << GPFPU);
    if(ctsActive == HIGH)
      USC0(0) |= (1 << UCCTSI);
    else
      USC0(0) &= ~(1 << UCCTSI);
    USC0(0) |= (1 << UCTXHFE);
  }
  else
  {
    USC0(0) &= ~((1 << UCTXHFE) | (1 << UCCTSI));
    if(hwFlowTx)
      pinMode(HW_FLOW_PIN_CTS, INPUT); // a GPIO again (S49 moved it, or not RTS/CTS)
  }
  if(rx)
  {
    pinMode(HW_FLOW_PIN_RTS, FUNCTION_4);
    if(rtsActive == HIGH)
      USC0(0) |= (1 << UCRTSI);
    else
      USC0(0) &= ~(1 << UCRTSI);
    USC1(0) = (USC1(0) & ~(0x7F << UCRXHFT)) | (HW_FLOW_RX_THRESHOLD << UCRXHFT) | (1 << UCRXHFE);
  }
  else
  {
    USC1(0) &= ~(1 << UCRXHFE);
    USC0(0) &= ~(1 << UCRTSI);
    if(hwFlowRx)
    {
      if(pinRTS == HW_FLOW_PIN_RTS) // still RTS, set by software
      {
        pinMode(HW_FLOW_PIN_RTS, OUTPUT);
        s_pinWrite(pinRTS, rtsActive);
      }
      else
        pinMode(HW_FLOW_PIN_RTS, INPUT);
    }
  }
  hwFlowTx = tx;
  hwFlowRx = rx;
# if HW_FLOW_RX_HOLD
  CoreUart *u = SerialUart::of(HWSerial);
  if((u != NULL) && u->rx_enabled)
  {
    ETS_UART_INTR_DISABLE();
    ETS_UART_INTR_ATTACH(rx ? serialRxIsr : uart_isr, (void *)u);
    rxHeld = false;
    USIE(0) |= (1 << UIFF);
    ETS_UART_INTR_ENABLE();
  }
# endif
#endif
}

#ifdef ZIMODEM_ESP32
/* Into the TX FIFO, as many as fit now. Not HWSerial.write(): without a TX
 * buffer the driver waits there for the FIFO to run (nearly) empty, at each
 * call, so a byte a call was slow and nothing else ran meanwhile. */
static int serialFifoWrite(const uint8_t *p, int n)
{
  n = uart_tx_chars((uart_port_t)MAIN_UART_NUM, (const char *)p, n);
  for(int i = 0; logFileOpen && (i < n); i++)
    logSerialOut(p[i]);
  return (n > 0) ? n : 0;
}
#endif

static void serialOutDeque()
{
#ifdef ZIMODEM_ESP32
  if(serialDelayMs <= 0)
  {
    while(TBUFhead != TBUFtail)
    {
      int n = dequeSize - (SER_BUFSIZE - (int)HWSerial.availableForWrite());
      int run = ((TBUFtail > TBUFhead) ? TBUFtail : SER_WRITE_BUFSIZE) - TBUFhead;
      if(n > run)
        n = run;
      if((n <= 0) || ((n = serialFifoWrite(&TBUF[TBUFhead], n)) == 0))
        break;
      TBUFhead = (TBUFhead + n) % SER_WRITE_BUFSIZE;
    }
    return;
  }
  while((TBUFhead != TBUFtail)
  &&((SER_BUFSIZE - HWSerial.availableForWrite())<dequeSize))
#else
  if(hwFlowTx)
  {
    // the UART holds the FIFO while CTS is inactive: fill it, but to 127
    // bytes only. availableForWrite() is 128 less the FIFO's count, while
    // write() takes 127 as full and spins on it without yielding: the 128th
    // byte, with CTS held, ended in a soft WDT reset (epc1 in
    // uart_tx_fifo_available, user's ATI12, bd xir.13).
    int room = HWSerial.availableForWrite() - 1;
    while((TBUFhead != TBUFtail) && (room-- > 0))
    {
      serialDirectWrite(TBUF[TBUFhead]);
      TBUFhead++;
      if(TBUFhead >= SER_WRITE_BUFSIZE)
        TBUFhead = 0;
    }
    return;
  }
  if((TBUFhead != TBUFtail)
  &&(HWSerial.availableForWrite()>=SER_BUFSIZE)) // necessary for esp8266 flow control
#endif
  {
    serialDirectWrite(TBUF[TBUFhead]);
    TBUFhead++;
    if(TBUFhead >= SER_WRITE_BUFSIZE)
      TBUFhead = 0;
  }
}

static int serialOutBufferBytesRemaining()
{
  if(TBUFtail == TBUFhead)
    return SER_WRITE_BUFSIZE-1;
  else
  if(TBUFtail > TBUFhead)
  {
    int used = TBUFtail - TBUFhead;
    return SER_WRITE_BUFSIZE - used -1;
  }
  else
    return TBUFhead - TBUFtail - 1;
}

static void enqueSerialOut(uint8_t c)
{
  TBUF[TBUFtail] = c;
  TBUFtail++;
  if(TBUFtail >= SER_WRITE_BUFSIZE)
    TBUFtail = 0;
}

static void clearSerialOutBuffer()
{
  TBUFtail=TBUFhead;
}

static void ensureSerialBytes(int num)
{
  if(serialOutBufferBytesRemaining()<1)
  {
    serialOutDeque();
    while(serialOutBufferBytesRemaining()<1)
      yield();
  }
}

static void flushSerial()
{
  while(TBUFtail != TBUFhead)
  {
    serialOutDeque();
    yield();
  }
  hwSerialFlush();
}

ZSerial::ZSerial()
{
}

void ZSerial::setPetsciiMode(bool petscii)
{
  petsciiMode = petscii;
}

bool ZSerial::isPetsciiMode()
{
  return petsciiMode;
}

void ZSerial::setFlowControlType(FlowControlType type)
{
  flowControlType = type;
  hwFlowType = type;
  serialHwFlowApply();
#ifdef ZIMODEM_ESP32
  if(flowControlType == FCT_RTSCTS)
  {
    uart_set_hw_flow_ctrl(MAIN_UART_NUM,UART_HW_FLOWCTRL_DISABLE,0);
    uint32_t invertMask = 0;
    if(pinSupport[pinCTS])
    {
      uart_set_pin(MAIN_UART_NUM, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, /*cts_io_num*/pinCTS);
      // cts is input to me, output to true RS232
      if(ctsActive == HIGH)
#       ifdef UART_INVERSE_CTS
          invertMask = invertMask | UART_INVERSE_CTS;
#       else
          invertMask = invertMask | UART_SIGNAL_CTS_INV;
#       endif
    }
    if(pinSupport[pinRTS])
    {
      uart_set_pin(MAIN_UART_NUM, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, /*rts_io_num*/ pinRTS, UART_PIN_NO_CHANGE);
      s_pinWrite(pinRTS, rtsActive);
      // rts is output to me, input to true RS232
      if(rtsActive == HIGH)
#       ifdef UART_INVERSE_RTS
          invertMask = invertMask | UART_INVERSE_RTS;
#       else
          invertMask = invertMask | UART_SIGNAL_RTS_INV;
#       endif
    }
    //debugPrintf("invert = %d magic values = %d %d, RTS_HIGH=%d, RTS_LOW=%d HIGHHIGH=%d LOWLOW=%d\r\n",
    //            invertMask,ctsActive,rtsActive, DEFAULT_RTS_ACTIVE, DEFAULT_RTS_INACTIVE, HIGH, LOW);
    if(invertMask != 0)
      uart_set_line_inverse(MAIN_UART_NUM, invertMask);
    const int CUTOFF = 100;
    if(pinSupport[pinRTS])
    {
      if(pinSupport[pinCTS])
        uart_set_hw_flow_ctrl(MAIN_UART_NUM,UART_HW_FLOWCTRL_CTS_RTS,CUTOFF);
      else
        uart_set_hw_flow_ctrl(MAIN_UART_NUM,UART_HW_FLOWCTRL_CTS_RTS,CUTOFF);
    }
    else
    if(pinSupport[pinCTS])
      uart_set_hw_flow_ctrl(MAIN_UART_NUM,UART_HW_FLOWCTRL_CTS_RTS,CUTOFF);
  }
  else
    uart_set_hw_flow_ctrl(MAIN_UART_NUM,UART_HW_FLOWCTRL_DISABLE,0);
#endif
}

FlowControlType ZSerial::getFlowControlType()
{
  return flowControlType;
}

void ZSerial::setXON(bool isXON)
{
  XON_STATE = isXON;
}

int ZSerial::getConfigFlagBitmap()
{
  return 
       (isPetsciiMode()?FLAG_PETSCII:0)
      |((getFlowControlType()==FCT_RTSCTS)?FLAG_RTSCTS:0)
      |((getFlowControlType()==FCT_NORMAL)?FLAG_XONXOFF:0)
      |((getFlowControlType()==FCT_AUTOOFF)?FLAG_XONXOFF:0)
      |((getFlowControlType()==FCT_MANUAL)?FLAG_XONXOFF:0);
}

bool ZSerial::isXON()
{
  return XON_STATE;
}

bool ZSerial::isSerialOut()
{
  switch(flowControlType)
  {
  case FCT_RTSCTS:
    if(pinSupport[pinCTS])
    {
      //debugPrintf("CTS: pin %d (%d == %d)\r\n",pinCTS,digitalRead(pinCTS),ctsActive);
      return (digitalRead(pinCTS) == ctsActive);
    }
    return true;
  case FCT_NORMAL:
  case FCT_AUTOOFF:
  case FCT_MANUAL:
    break;
  case FCT_DISABLED:
    return true;
  case FCT_INVALID:
    return true;
  }
  return XON_STATE;
}

bool ZSerial::isSerialCancelled()
{
  if(flowControlType == FCT_RTSCTS)
  {
    if(pinSupport[pinCTS])
    {
      //debugPrintf("CTS: pin %d (%d == %d)\r\n",pinCTS,digitalRead(pinCTS),ctsActive);
      return (digitalRead(pinCTS) == ctsInactive);
    }
  }
  return false;
}

bool ZSerial::isSerialHalted()
{
  return !isSerialOut();
}

void ZSerial::enqueByte(uint8_t c)
{
  if(TBUFtail == TBUFhead)
  {
    switch(flowControlType)
    {
    case FCT_DISABLED:
    case FCT_INVALID:
#ifdef ZIMODEM_ESP32
      if((serialDelayMs <= 0) && (serialFifoWrite(&c, 1) == 1))
        return;
      if(serialDelayMs > 0)
#else
      if((HWSerial.availableForWrite() > 0)
      &&(HWSerial.available() == 0))
#endif
      {
        serialDirectWrite(c);
        return;
      }
      break;
    case FCT_RTSCTS:
#ifdef ZIMODEM_ESP32
      if((serialDelayMs <= 0) && isSerialOut() && (serialFifoWrite(&c, 1) == 1))
        return;
      if((serialDelayMs > 0) && isSerialOut())
#else
      if(hwFlowTx ? (HWSerial.availableForWrite() > 1) // the UART watches CTS; 127 is full (serialOutDeque)
      : ((HWSerial.availableForWrite() >= SER_BUFSIZE) // necessary for esp8266 flow control
        &&(isSerialOut())))
#endif
      {
        serialDirectWrite(c);
        return;
      }
      break;
    case FCT_NORMAL:
    case FCT_AUTOOFF:
    case FCT_MANUAL:
      if((HWSerial.availableForWrite() >= SER_BUFSIZE)
      &&(HWSerial.available() == 0)
      &&(XON_STATE))
      {
        serialDirectWrite(c);
        return;
      }
      break;
    }
  }
  // the car jam of blocked bytes stops HERE
  //debugPrintf("%d\r\n",serialOutBufferBytesRemaining());
  while(serialOutBufferBytesRemaining()<1)
  {
    if(!isSerialOut())
      delay(1);
    else
      serialOutDeque();
    yield();
  }
  enqueSerialOut(c);
}

void ZSerial::prints(const char *expr)
{
  if(!petsciiMode)
  {
    for(int i=0;expr[i]!=0;i++)
    {
      enqueByte(expr[i]);
    }
  }
  else
  {
    for(int i=0;expr[i]!=0;i++)
    {
      enqueByte(ascToPetcii(expr[i]));
    }
  }
}

void ZSerial::printi(int i)
{
  char buf[12];
  prints(itoa(i, buf, 10));
}

void ZSerial::printd(double f)
{
  char buf[12];
  prints(dtostrf(f, 2, 2, buf));
}

void ZSerial::printc(const char c)
{
  if(!petsciiMode)
    enqueByte(c);
  else
    enqueByte(ascToPetcii(c));
}

void ZSerial::printc(uint8_t c)
{
  if(!petsciiMode)
    enqueByte(c);
  else
    enqueByte(ascToPetcii(c));
}

void ZSerial::printb(uint8_t c)
{
  enqueByte(c);
}

size_t ZSerial::write(uint8_t c)
{
  enqueByte(c);
  return 1;
}

size_t ZSerial::write(uint8_t *buf, int bufSz)
{
  for(int i=0;i<bufSz;i++)
    enqueByte(buf[i]);
  return bufSz;
}

void ZSerial::prints(String str)
{
  prints(str.c_str());
}


void ZSerial::printf(const char* format, ...) 
{
  va_list arglist;
  va_start(arglist, format);
  vsnprintf(FBUF, sizeof(FBUF), format, arglist);
  prints(FBUF);
  va_end(arglist);
}

void ZSerial::flushAlways()
{
  while(TBUFtail != TBUFhead)
  {
    hwSerialFlush();
    serialOutDeque();
    yield();
    delay(1);
  }
  hwSerialFlush();
}

void ZSerial::flush()
{
  while((TBUFtail != TBUFhead) && (isSerialOut()))
  {
    hwSerialFlush();
    serialOutDeque();
    yield();
    delay(1);
  }
  hwSerialFlush();
}

int ZSerial::availableForWrite()
{
  return serialOutBufferBytesRemaining();
}

char ZSerial::drainForXonXoff()
{
  char ch = '\0';
  while(HWSerial.available()>0)
  {
    ch=HWSerial.read();
    logSerialIn(ch);
    if(ch == 3)
      break;
    switch(flowControlType)
    {
      case FCT_NORMAL:
        if((!XON_STATE) && (ch == 17))
          XON_STATE=true;
        else
        if((XON_STATE) && (ch == 19))
          XON_STATE=false;
        break;
      case FCT_AUTOOFF:
      case FCT_MANUAL:
        if((!XON_STATE) && (ch == 17))
          XON_STATE=true;
        else
          XON_STATE=false;
        break;
      case FCT_INVALID:
        break;
      case FCT_RTSCTS:
        break;
    }
  }
  return ch;
}

int ZSerial::available() 
{ 
  int avail = HWSerial.available();
  if(avail == 0)
  {
      if((TBUFtail != TBUFhead) && isSerialOut())
        serialOutDeque();
  }
  return avail;
}

int ZSerial::read() 
{ 
  int c=HWSerial.read();
  if(c == -1)
  {
    if((TBUFtail != TBUFhead) && isSerialOut())
      serialOutDeque();
  }
  else
    logSerialIn(c);
  return c;
}

int ZSerial::peek() 
{ 
  return HWSerial.peek(); 
}
