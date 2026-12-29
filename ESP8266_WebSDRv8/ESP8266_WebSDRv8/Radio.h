// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// ESPBoOm8266 WebSDR V8.5. Include once in the sketch before any initialized data.
// Based on ESP8266_WebSDR_V4 (e0feab0), CartoRF and ESP8266-LTE (cd99bd1).
// PM notifications and all transport activity belong outside begin() ... end().
/*
  RX PHY tuning, PBUS gain and IQ estimator setup adapted from SP8ESA.
  https://github.com/SP8ESA/ESP8266_2.4GHz_SSB_TRX

  MIT License

  Copyright (c) 2026 SP8ESA

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  SOFTWARE.
*/
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <stdint.h>
#include <string.h>

#if !defined(NONOSDK22x_190703)
#error "Use ESP8266 core 3.1.2 and its default NONOSDK22x_190703"
#endif
#ifndef WEBSDR_MAC_IDLE_WAIT_US
#define WEBSDR_MAC_IDLE_WAIT_US 10000
#endif
#ifndef WEBSDR_RX_GATE_IDLE_US
#define WEBSDR_RX_GATE_IDLE_US 250
#endif

struct CaptureStorage {
  volatile uint32_t words[2048];
  volatile uint32_t guard[16];
};
extern CaptureStorage iqStorage;
static_assert(sizeof(CaptureStorage)==0x2040,"Unexpected BANK0 storage size");
// BANK0's target address is hardwired. Linker and runtime checks are both required.
CaptureStorage iqStorage __attribute__((section(".data"),used,aligned(4))) =
    {{0x49514350},{0x47554152}};

// ===== FastCrc32.h =====
#include <stddef.h>
#include <stdint.h>

#if __cplusplus < 201703L
#error "FastCrc32 requires C++17 inline variables (Arduino ESP8266 core 3.1.2 default)."
#endif

// CRC-32/ISO-HDLC (IEEE): reflected polynomial 0xEDB88320, initial and final
// XOR 0xFFFFFFFF. CRC of "123456789" is 0xCBF43926.
//
// Keep this as normal const data, without PROGMEM/ICACHE_RODATA_ATTR. ESP8266
// places the table in DRAM .rodata. One C++17 inline variable shares a single
// 1024-byte table across translation units and adds no .data initializer.
// IRQ masking does not disable the instruction cache. This helper allocates
// nothing and calls no SDK or callbacks. The caller still owns IRQ/RF state.
namespace FastCrc32 {
inline constexpr uint32_t Initial = 0xFFFFFFFFu;
inline constexpr uint32_t Table[256] = {
  0x00000000u, 0x77073096u, 0xEE0E612Cu, 0x990951BAu, 0x076DC419u, 0x706AF48Fu, 0xE963A535u, 0x9E6495A3u,
  0x0EDB8832u, 0x79DCB8A4u, 0xE0D5E91Eu, 0x97D2D988u, 0x09B64C2Bu, 0x7EB17CBDu, 0xE7B82D07u, 0x90BF1D91u,
  0x1DB71064u, 0x6AB020F2u, 0xF3B97148u, 0x84BE41DEu, 0x1ADAD47Du, 0x6DDDE4EBu, 0xF4D4B551u, 0x83D385C7u,
  0x136C9856u, 0x646BA8C0u, 0xFD62F97Au, 0x8A65C9ECu, 0x14015C4Fu, 0x63066CD9u, 0xFA0F3D63u, 0x8D080DF5u,
  0x3B6E20C8u, 0x4C69105Eu, 0xD56041E4u, 0xA2677172u, 0x3C03E4D1u, 0x4B04D447u, 0xD20D85FDu, 0xA50AB56Bu,
  0x35B5A8FAu, 0x42B2986Cu, 0xDBBBC9D6u, 0xACBCF940u, 0x32D86CE3u, 0x45DF5C75u, 0xDCD60DCFu, 0xABD13D59u,
  0x26D930ACu, 0x51DE003Au, 0xC8D75180u, 0xBFD06116u, 0x21B4F4B5u, 0x56B3C423u, 0xCFBA9599u, 0xB8BDA50Fu,
  0x2802B89Eu, 0x5F058808u, 0xC60CD9B2u, 0xB10BE924u, 0x2F6F7C87u, 0x58684C11u, 0xC1611DABu, 0xB6662D3Du,
  0x76DC4190u, 0x01DB7106u, 0x98D220BCu, 0xEFD5102Au, 0x71B18589u, 0x06B6B51Fu, 0x9FBFE4A5u, 0xE8B8D433u,
  0x7807C9A2u, 0x0F00F934u, 0x9609A88Eu, 0xE10E9818u, 0x7F6A0DBBu, 0x086D3D2Du, 0x91646C97u, 0xE6635C01u,
  0x6B6B51F4u, 0x1C6C6162u, 0x856530D8u, 0xF262004Eu, 0x6C0695EDu, 0x1B01A57Bu, 0x8208F4C1u, 0xF50FC457u,
  0x65B0D9C6u, 0x12B7E950u, 0x8BBEB8EAu, 0xFCB9887Cu, 0x62DD1DDFu, 0x15DA2D49u, 0x8CD37CF3u, 0xFBD44C65u,
  0x4DB26158u, 0x3AB551CEu, 0xA3BC0074u, 0xD4BB30E2u, 0x4ADFA541u, 0x3DD895D7u, 0xA4D1C46Du, 0xD3D6F4FBu,
  0x4369E96Au, 0x346ED9FCu, 0xAD678846u, 0xDA60B8D0u, 0x44042D73u, 0x33031DE5u, 0xAA0A4C5Fu, 0xDD0D7CC9u,
  0x5005713Cu, 0x270241AAu, 0xBE0B1010u, 0xC90C2086u, 0x5768B525u, 0x206F85B3u, 0xB966D409u, 0xCE61E49Fu,
  0x5EDEF90Eu, 0x29D9C998u, 0xB0D09822u, 0xC7D7A8B4u, 0x59B33D17u, 0x2EB40D81u, 0xB7BD5C3Bu, 0xC0BA6CADu,
  0xEDB88320u, 0x9ABFB3B6u, 0x03B6E20Cu, 0x74B1D29Au, 0xEAD54739u, 0x9DD277AFu, 0x04DB2615u, 0x73DC1683u,
  0xE3630B12u, 0x94643B84u, 0x0D6D6A3Eu, 0x7A6A5AA8u, 0xE40ECF0Bu, 0x9309FF9Du, 0x0A00AE27u, 0x7D079EB1u,
  0xF00F9344u, 0x8708A3D2u, 0x1E01F268u, 0x6906C2FEu, 0xF762575Du, 0x806567CBu, 0x196C3671u, 0x6E6B06E7u,
  0xFED41B76u, 0x89D32BE0u, 0x10DA7A5Au, 0x67DD4ACCu, 0xF9B9DF6Fu, 0x8EBEEFF9u, 0x17B7BE43u, 0x60B08ED5u,
  0xD6D6A3E8u, 0xA1D1937Eu, 0x38D8C2C4u, 0x4FDFF252u, 0xD1BB67F1u, 0xA6BC5767u, 0x3FB506DDu, 0x48B2364Bu,
  0xD80D2BDAu, 0xAF0A1B4Cu, 0x36034AF6u, 0x41047A60u, 0xDF60EFC3u, 0xA867DF55u, 0x316E8EEFu, 0x4669BE79u,
  0xCB61B38Cu, 0xBC66831Au, 0x256FD2A0u, 0x5268E236u, 0xCC0C7795u, 0xBB0B4703u, 0x220216B9u, 0x5505262Fu,
  0xC5BA3BBEu, 0xB2BD0B28u, 0x2BB45A92u, 0x5CB36A04u, 0xC2D7FFA7u, 0xB5D0CF31u, 0x2CD99E8Bu, 0x5BDEAE1Du,
  0x9B64C2B0u, 0xEC63F226u, 0x756AA39Cu, 0x026D930Au, 0x9C0906A9u, 0xEB0E363Fu, 0x72076785u, 0x05005713u,
  0x95BF4A82u, 0xE2B87A14u, 0x7BB12BAEu, 0x0CB61B38u, 0x92D28E9Bu, 0xE5D5BE0Du, 0x7CDCEFB7u, 0x0BDBDF21u,
  0x86D3D2D4u, 0xF1D4E242u, 0x68DDB3F8u, 0x1FDA836Eu, 0x81BE16CDu, 0xF6B9265Bu, 0x6FB077E1u, 0x18B74777u,
  0x88085AE6u, 0xFF0F6A70u, 0x66063BCAu, 0x11010B5Cu, 0x8F659EFFu, 0xF862AE69u, 0x616BFFD3u, 0x166CCF45u,
  0xA00AE278u, 0xD70DD2EEu, 0x4E048354u, 0x3903B3C2u, 0xA7672661u, 0xD06016F7u, 0x4969474Du, 0x3E6E77DBu,
  0xAED16A4Au, 0xD9D65ADCu, 0x40DF0B66u, 0x37D83BF0u, 0xA9BCAE53u, 0xDEBB9EC5u, 0x47B2CF7Fu, 0x30B5FFE9u,
  0xBDBDF21Cu, 0xCABAC28Au, 0x53B39330u, 0x24B4A3A6u, 0xBAD03605u, 0xCDD70693u, 0x54DE5729u, 0x23D967BFu,
  0xB3667A2Eu, 0xC4614AB8u, 0x5D681B02u, 0x2A6F2B94u, 0xB40BBE37u, 0xC30C8EA1u, 0x5A05DF1Bu, 0x2D02EF8Du,
};
static_assert(sizeof(Table) == 1024, "Unexpected CRC table size");

// Takes/returns the unfinalized running CRC, matching the old crc32Byte API.
inline __attribute__((always_inline)) uint32_t updateByte(uint32_t crc,
                                                         uint8_t value) {
  return (crc >> 8) ^ Table[uint8_t(crc ^ value)];
}
inline uint32_t finish(uint32_t crc) { return crc ^ 0xFFFFFFFFu; }
inline uint32_t update(uint32_t crc, const void *data, size_t length) {
  const uint8_t *bytes = static_cast<const uint8_t *>(data);
  for (size_t i = 0; i < length; ++i) crc = updateByte(crc, bytes[i]);
  return crc;
}
inline uint32_t digest(const void *data, size_t length) {
  return finish(update(Initial, data, length));
}

// Read each volatile BANK0 word once and hash its four little-endian bytes,
// exactly matching the previous hashWords implementation and RAW protocol.
inline uint32_t digestWordsLE(const volatile uint32_t *words, size_t count) {
  uint32_t crc = Initial;
  for (size_t i = 0; i < count; ++i) {
    uint32_t word = words[i];
    for (uint8_t byte = 0; byte < 4; ++byte) {
      crc = updateByte(crc, uint8_t(word));
      word >>= 8;
    }
  }
  return finish(crc);
}
}  // namespace FastCrc32

extern "C" {
#include "user_interface.h"
extern char _data_start,_bss_start,_bss_end;
// SDK22 exported BSS OBJECT (not a pointer). Only its first flag word is read.
extern uint8_t chip6_sleep_params[];
// SDK22 C bool is an unsigned byte; both routines return explicit0/1.
// lmacIsIdle accepts exactly the8 software queues0..7 (36-byte records).
bool lmacIsActive(void);
bool lmacIsIdle(uint8_t ac);
extern uint8_t chip6_phy_init_ctrl[];
extern int16_t phy_freq_offset;
void set_rf_freq_offset(int xtalSelector,int baseMHz,int offsetQ10MHz);
void ram_rfpll_set_freq(int baseMHz,int xtalSelector,int offsetQ10MHz,uint8_t out[3]);
}

#if !defined(F_CPU) || F_CPU != 160000000L
#error "WebSDR capture requires CPU160MHz"
#endif
#if !defined(MMU_ICACHE_SIZE) || !defined(MMU_IRAM_SIZE) || MMU_ICACHE_SIZE!=0x8000 || MMU_IRAM_SIZE!=0x8000
#error "WebSDR capture requires 32KB cache +32KB IRAM"
#endif

namespace R8 {
namespace {
enum class IqStatus : uint8_t {
  NotReady=0,Ok,BadSize,Busy,BadContext,WrongClock,MemoryLayout,
  RadioInit,ProfileMismatch,Timeout,StaleDone,CountMismatch,
  NotWritten,Overrun,DisarmFailed,
  UnsupportedRetune,NotAssociated,RadioRestore,PowerSaveControl
};
struct IqResult {
  IqStatus code;
  uint32_t sequence,requested;
  uint32_t armed,done,status,after,cycles;
  uint32_t changed,beyond,guards;
  bool sawLow,valid;
  int64_t sumA,sumB,energy;
  bool radioRestoreOK;
  uint32_t hash;
};

struct BorrowStatus {
  bool ready,busy,memoryLayoutOK,profile,radioRestored,retuneSupported;
  uint16_t requestedMHz,actualCaptureMHz;
  uint8_t gain,apChannel;
  int32_t offset1024;
  uint32_t borrowCount,restoreCount,restoreFailures;
  uint32_t restoreMismatchIndex,restoreExpected,restoreObserved,restoreMask;
  uint32_t beforePbus[3],afterPbus[3];
  bool originalPbusAutomatic;
  uint32_t dataAddress,guardAddress,bssStart;
  uint32_t bufferHash,bufferHashChecks,bufferHashFailures;
  uint32_t borrowCycles;
  // This backend keeps the SDK logical channel at home and directly programs
  // the native PLL for EVERY physical target, including zero offset. Only
  // divider/calibration readback verifies the physical programmed target.
  // A logical channel getter never proves target frequency or RF lock.
  uint8_t captureChannel;
  bool retuneNeeded,retuneVerified,rfRestoreVerified;
  uint32_t retuneCycles,retuneRestoreCycles,retuneCount,retuneRestoreFailures;
  uint8_t fineExpected[3],fineObserved[3];
  bool fineCalibrationDone;
  int16_t nativeOffsetBefore,nativeOffsetAfter;
  uint32_t savedRetuneControl,returnedRetuneControl;
  uint32_t macAdmissionChecks,macBusyRetries,macWaitCycles,macMaxWaitCycles,macAdmissionTimeouts;
  uint8_t macLastIdleMask;
  bool macLastActive;
  uint8_t macHardware410,macHardware1D0;
  uint32_t macImmediateBusyAborts,macHomeBusyObservations;
  uint32_t rxGateCount,rxGateRestoreCount,rxGateFailures,rxGateTimeouts,rxGateRestoreFailures;
  uint32_t rxGateWaitCycles,rxGateMaxWaitCycles,rxGateLastLoanCycles,rxGateProbeCount;
  uint32_t rxGateControlBefore,rxGateControlGated,rxGateControlReturned;
  uint32_t rxGateStopBefore,rxGateStopReturned;
  uint8_t rxGateHardware410,rxGateHardware1D0;
  bool rxGateRestored;
  uint32_t rxSessionLoans,rxSessionRestores,rxSessionChecks,rxSessionReenabled;
  uint32_t rxSessionUnsupported,rxSessionAcquireTimeouts,rxSessionRestoreFailures;
  uint32_t rxSessionControlBefore,rxSessionControlDisabled,rxSessionControlReturned;
  uint32_t rxSessionLastControl,rxSessionSleepFlags,rxSessionLastStage;
  bool rxSessionActive,rxSessionRestored;
  uint32_t pllProgramCount,pllVerificationFailures,pllLogicalChannelFailures;
  uint16_t pllBaseMHz,pllTargetMHz;
  uint8_t logicalChannel;
  uint8_t homeBefore[3],homeExpected[3],homeObserved[3];
  bool pllOnlyBackend,homeBeforeCalibrationDone,homeCalibrationDone;
  bool homeReturnVerified,homeOracleUsed,expectedHomeRxReopen;
  const char *lastError;
};
constexpr uint32_t Base=0x3FFE8000u,Ctrl=0x3FF20E20u;
constexpr uint32_t IqStatusReg=0x3FF20E24u,Layout=0x3FF20E4Cu,CpuClock=0x3FF00014u;
constexpr uint32_t Arm=1u<<31,Done=1u<<18,Pulse=1u<<19;
constexpr uint32_t PbusCmd=0x60000594u,PbusStat=0x600005A0u,RxCtrl=0x60009B08u;
constexpr uint32_t RxStop=0x08000000u,TimeoutCycles=160000u;
constexpr uint32_t RetuneControl=0x600005C8u,RetuneControlMask=0x00F00000u;
constexpr uint32_t MacRxControl=0x3FF20004u,MacRxEnable=0x80000000u;
constexpr uint16_t MaxWords=2048,GuardWords=16;
// Keep the following state in BSS so that the IQ buffer stays first in .data.
static BorrowStatus state;
static IqResult result;
static bool lastValid,radioFault;
static uint16_t lastWords;
static uint32_t sequence;
struct Session {
  bool online;
  bool divided;
  bool active,fineDirty,fineActive;
  uint8_t homeChannel,mode,ownMac[6],bssid[6];
  uint32_t ip,netmask,gateway;
  uint32_t savedRetuneControl;
};
static Session session;
struct RxGateLoan {bool active;uint32_t enable,stop,start;};
static RxGateLoan rxGate;
struct SessionRxLoan {bool active,broken;uint32_t enable;};
static SessionRxLoan sessionRx;
struct Snapshot {uint32_t ctrl,layout,pbusCmd,rxCtrl;uint16_t pbus[3];};
static Snapshot saved;
static inline __attribute__((always_inline)) uint32_t rd(uint32_t a) {
  __asm__ volatile("memw" ::: "memory");return *reinterpret_cast<volatile uint32_t*>(a);
}
static inline __attribute__((always_inline)) void wr(uint32_t a,uint32_t v) {
  *reinterpret_cast<volatile uint32_t*>(a)=v;__asm__ volatile("memw" ::: "memory");
}
static inline __attribute__((always_inline)) uint32_t cycles() {uint32_t x;__asm__ volatile("rsr.ccount %0":"=a"(x));return x;}
static inline uint32_t processorStatus() {uint32_t x;__asm__ volatile("rsr.ps %0":"=a"(x));return x;}

// Only the two verified modes are written. The register transaction is bounded
// even during the interrupt-masked capture. Always return to direct conversion.
constexpr uint8_t DirectMode=0xC6,LowMode=0xE6;
static bool IRAM_ATTR mixerIO(bool write,uint8_t value,uint8_t &readback) {
  constexpr uint32_t port=0x60000D00u+4u*4u,busy=1u<<25;
  const uint32_t start=cycles();
  while(rd(port)&busy)if(uint32_t(cycles()-start)>32000u)return false;
  wr(port,101u|(write?((1u<<24)|(uint32_t(value)<<16)):0u));
  while(rd(port)&busy)if(uint32_t(cycles()-start)>32000u)return false;
  readback=uint8_t(rd(port)>>16);
  return true;
}
static bool IRAM_ATTR mixerIs(uint8_t expected) {
  uint8_t value=0;
  return mixerIO(false,0,value)&&value==expected;
}
static bool IRAM_ATTR setMixer(uint8_t mode) {
  uint8_t unused=0;
  return mixerIO(true,mode,unused)&&mixerIs(mode);
}
static bool IRAM_ATTR ensureDirect() {
  if(mixerIs(DirectMode))return true;
  return setMixer(DirectMode);
}
static bool stationOK() {
  const uint8_t sta=wifi_station_get_connect_status();
  return session.online?sta==STATION_GOT_IP:
    (sta!=STATION_GOT_IP && sta!=STATION_CONNECTING && wifi_get_channel()==6);
}
static bool fineReadback(uint8_t xtal,uint16_t baseMHz,int32_t offset);
static bool macObservedIdle() {
  ++state.macAdmissionChecks;
  state.macLastActive=lmacIsActive();
  uint8_t mask=0;
  for(uint8_t ac=0;ac<8;ac++)if(lmacIsIdle(ac))mask|=uint8_t(1u<<ac);
  state.macLastIdleMask=mask;
  // Same read-only hardware predicates used by SDK22 pm_check_mac_idle().
  state.macHardware410=uint8_t(rd(0x3FF20410u)&0xFu);
  state.macHardware1D0=uint8_t((rd(0x3FF201D0u)>>12)&0xFu);
  return !state.macLastActive&&mask==0xFFu&&!state.macHardware410&&!state.macHardware1D0;
}
static void recordMacWait(uint32_t start,bool timedOut) {
  const uint32_t elapsed=cycles()-start;
  state.macWaitCycles+=elapsed;
  if(elapsed>state.macMaxWaitCycles)state.macMaxWaitCycles=elapsed;
  if(timedOut)++state.macAdmissionTimeouts;
}
// Observation-only admission. On a successful masked check, ownership of the
// saved PS transfers to the ADC caller, which must restore it on every path.
// A busy check restores PS BEFORE yielding/retrying. These software getters
// do not reserve the autonomous radio or alter any hardware TX queue.
static bool awaitMacIdle(bool maskInterrupts,uint32_t *savedPs=nullptr) {
  const uint32_t start=cycles();
  bool retried=false;
  while(true) {
    if(retried&&uint32_t(cycles()-start)>=160u*uint32_t(WEBSDR_MAC_IDLE_WAIT_US)) {
      recordMacWait(start,true);return false;
    }
    // A previous busy observation may have yielded to SDK tasks. Re-check
    // requested channel/fine state BEFORE masking, keeping the SDK PLL
    // readback outside the bounded ADC IRQ guard.
    if(maskInterrupts) {
      if(wifi_get_channel()!=session.homeChannel||!stationOK()) {
        state.retuneVerified=false;recordMacWait(start,false);return false;
      }
      if(session.fineActive&&!fineReadback(chip6_phy_init_ctrl[1],
          state.pllBaseMHz,state.offset1024)) {
        state.retuneVerified=false;recordMacWait(start,false);return false;
      }
    }
    uint32_t ps=0;
    if(maskInterrupts)__asm__ volatile("rsil %0, 15\n\trsync":"=a"(ps)::"memory");
    if(macObservedIdle()) {
      if(uint32_t(cycles()-start)>=160u*uint32_t(WEBSDR_MAC_IDLE_WAIT_US)) {
        if(maskInterrupts)__asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
        recordMacWait(start,true);return false;
      }
      if(maskInterrupts)*savedPs=ps;
      recordMacWait(start,false);return true;
    }
    if(maskInterrupts)__asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
    ++state.macBusyRetries;
    // Do not run CONT/PP tasks on a foreign channel while waiting for queued
    // traffic which needs the AP. Return promptly so endSession can go home.
    const bool away=session.active&&(wifi_get_channel()!=session.homeChannel||session.fineActive);
    if(maskInterrupts||away||state.rxSessionActive) {
      ++state.macImmediateBusyAborts;recordMacWait(start,false);return false;
    }
    retried=true;
    if(uint32_t(cycles()-start)>=160u*uint32_t(WEBSDR_MAC_IDLE_WAIT_US)) {
      recordMacWait(start,true);return false;
    }
    yield();
  }
}
static uint32_t sessionSleepFlags() {
  const volatile uint8_t *bytes=chip6_sleep_params;
  uint32_t flags=0;
  for(uint8_t i=0;i<4;i++)flags|=uint32_t(bytes[i])<<(8u*i);
  state.rxSessionSleepFlags=flags;return flags;
}
static bool sessionSleepEligible() {
  sessionSleepFlags();
  // The PLL-only path never calls the native channel setter away from home.
  // Its helper does not inspect bit25, so that native-wake flag is telemetry,
  // not a rejection condition. No private sleep flag is modified.
  if(wifi_get_sleep_type()!=NONE_SLEEP_T) {
    ++state.rxSessionUnsupported;return false;
  }
  return true;
}
// Stages:1 acquisition,2 before setter,3 after setter,4 before fine,
// 5 after fine,6 before ADC/probe,7 after ADC/probe,8 before home,9 after home.
// These are boundary observations, not proof of uninterrupted exclusive radio
// ownership. In particular, a reopened RX bit is NEVER silently re-cleared.
static bool observeSessionRx(uint32_t stage,bool checkSleep) {
  ++state.rxSessionChecks;state.rxSessionLastStage=stage;
  state.rxSessionLastControl=rd(MacRxControl);
  bool ok=true;
  if(checkSleep&&!sessionSleepEligible())ok=false;
  state.logicalChannel=wifi_get_channel();
  if(session.active&&state.logicalChannel!=session.homeChannel) {
    ++state.pllLogicalChannelFailures;ok=false;
  }
  if(sessionRx.active&&(state.rxSessionLastControl&MacRxEnable)) {
    ++state.rxSessionReenabled;
    ok=false;
  }
  if(!ok)sessionRx.broken=true;
  return ok&&!sessionRx.broken;
}
static bool releaseSessionRx() {
  if(!sessionRx.active)return state.rxSessionRestored;
  uint32_t ps;__asm__ volatile("rsil %0, 15\n\trsync":"=a"(ps)::"memory");
  wr(MacRxControl,(rd(MacRxControl)&~MacRxEnable)|sessionRx.enable);
  state.rxSessionControlReturned=rd(MacRxControl);
  const bool restored=(state.rxSessionControlReturned&MacRxEnable)==sessionRx.enable;
  sessionRx.active=false;state.rxSessionActive=false;state.rxSessionRestored=restored;
  ++state.rxSessionRestores;
  if(!restored)++state.rxSessionRestoreFailures;
  __asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
  return restored;
}
static bool acquireSessionRx() {
  state.rxSessionRestored=true;sessionRx.broken=false;
  if(!sessionSleepEligible()) {state.lastError="rx_session_sleep_path_unsupported";return false;}
  if(!awaitMacIdle(false)) {state.lastError="mac_busy_before_session_gate";return false;}
  uint32_t ps;__asm__ volatile("rsil %0, 15\n\trsync":"=a"(ps)::"memory");
  sessionSleepFlags();
  const bool unsupportedSleep=wifi_get_sleep_type()!=NONE_SLEEP_T;
  if(unsupportedSleep||!macObservedIdle()) {
    __asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
    if(unsupportedSleep){++state.rxSessionUnsupported;state.lastError="rx_session_sleep_path_unsupported";}
    else {++state.macImmediateBusyAborts;state.lastError="mac_busy_at_session_gate";}
    return false;
  }
  const uint32_t originalStop=rd(RxCtrl)&RxStop;
  state.rxSessionControlBefore=rd(MacRxControl);sessionRx.enable=state.rxSessionControlBefore&MacRxEnable;
  sessionRx.active=true;state.rxSessionActive=true;state.rxSessionRestored=false;++state.rxSessionLoans;
  wr(RxCtrl,rd(RxCtrl)|RxStop);
  wr(MacRxControl,rd(MacRxControl)&~MacRxEnable);
  state.rxSessionControlDisabled=rd(MacRxControl);
  bool ready=!(state.rxSessionControlDisabled&MacRxEnable)&&(rd(RxCtrl)&RxStop);
  const uint32_t start=cycles();
  while(ready) {
    const uint32_t a=rd(0x3FF20410u)&0xFu,b=(rd(0x3FF201D0u)>>12)&0xFu;
    if(!a&&!b)break;
    if(uint32_t(cycles()-start)>=160u*uint32_t(WEBSDR_RX_GATE_IDLE_US)) {
      ++state.rxSessionAcquireTimeouts;ready=false;break;
    }
  }
  // The long loan owns only MAC RX-enable. SDK channel setters legitimately
  // stop/start digital PHY RX; never hold PHY_RX_STOP across those calls.
  wr(RxCtrl,(rd(RxCtrl)&~RxStop)|originalStop);
  ready=ready&&((rd(RxCtrl)&RxStop)==originalStop);
  if(!ready) {
    wr(MacRxControl,(rd(MacRxControl)&~MacRxEnable)|sessionRx.enable);
    state.rxSessionControlReturned=rd(MacRxControl);
    state.rxSessionRestored=((state.rxSessionControlReturned&MacRxEnable)==sessionRx.enable)&&
      ((rd(RxCtrl)&RxStop)==originalStop);
    sessionRx.active=false;state.rxSessionActive=false;++state.rxSessionRestores;
    if(!state.rxSessionRestored)++state.rxSessionRestoreFailures;
    state.lastError="rx_session_gate_acquire_failed";
  }
  __asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
  if(!ready)return false;
  return observeSessionRx(1,true);
}
static uint16_t pbusRead(uint8_t selector,uint8_t bank) {
  using Fn=uint32_t(*)(uint32_t,uint32_t);
  return uint16_t(reinterpret_cast<Fn>(0x400074D8u)(selector,bank)&0x1FFu);
}
static bool pbusWrite(uint8_t selector,uint8_t bank,uint16_t value) {
  uint32_t command=rd(PbusCmd)&0xFFFF0001u;
  command|=uint32_t(bank&3u)<<14;command|=uint32_t(value&0x1FFu)<<5;
  command|=uint32_t(selector&7u)<<2;wr(PbusCmd,command|2u);
  const uint32_t start=cycles();
  while(rd(PbusStat)&0x80000000u) {
    if(uint32_t(cycles()-start)>160u*2500u) {wr(PbusCmd,rd(PbusCmd)&~2u);return false;}
  }
  wr(PbusCmd,rd(PbusCmd)&~2u);return true;
}
static uint16_t gainCoarse(uint8_t index) {
  switch(index/6u) {case 0:return 0;case 1:return 0x40;case 2:return 0x60;case 3:return 0x70;default:return 0x78;}
}

// Temporary hardware RX loan only. Never call wDevDisableRx(), whose native
// implementation also changes an SDK-private software flag. Native sleep
// orders PHY_RX_STOP before clearing this MAC RX-enable bit; preserve that
// order, then wait only on hardware fields while CPU interrupts are masked.
static bool beginRxGate() {
  if(sessionRx.active&&!observeSessionRx(6,false))return false;
  rxGate.active=true;rxGate.start=cycles();++state.rxGateCount;
  state.rxGateRestored=false;
  state.rxGateControlBefore=rd(MacRxControl);state.rxGateStopBefore=rd(RxCtrl);
  rxGate.enable=state.rxGateControlBefore&MacRxEnable;
  rxGate.stop=state.rxGateStopBefore&RxStop;
  wr(RxCtrl,rd(RxCtrl)|RxStop);
  if(!sessionRx.active)wr(MacRxControl,rd(MacRxControl)&~MacRxEnable);
  state.rxGateControlGated=rd(MacRxControl);
  const uint32_t start=cycles();
  if((state.rxGateControlGated&MacRxEnable)||!(rd(RxCtrl)&RxStop)) {
    ++state.rxGateFailures;return false;
  }
  while(true) {
    state.rxGateHardware410=uint8_t(rd(0x3FF20410u)&0xFu);
    state.rxGateHardware1D0=uint8_t((rd(0x3FF201D0u)>>12)&0xFu);
    const uint32_t elapsed=cycles()-start;
    if(!state.rxGateHardware410&&!state.rxGateHardware1D0) {
      state.rxGateWaitCycles+=elapsed;
      if(elapsed>state.rxGateMaxWaitCycles)state.rxGateMaxWaitCycles=elapsed;
      return true;
    }
    if(elapsed>=160u*uint32_t(WEBSDR_RX_GATE_IDLE_US)) {
      state.rxGateWaitCycles+=elapsed;
      if(elapsed>state.rxGateMaxWaitCycles)state.rxGateMaxWaitCycles=elapsed;
      ++state.rxGateTimeouts;++state.rxGateFailures;return false;
    }
  }
}
static bool endRxGate() {
  if(!rxGate.active)return true;
  // The ADC path has already restored its capture/PBUS state. Restore only
  // the two bits we own, preserving all other CURRENT fields in each word.
  wr(RxCtrl,(rd(RxCtrl)&~RxStop)|rxGate.stop);
  const bool violated=sessionRx.active&&!observeSessionRx(7,false);
  if(!sessionRx.active&&!violated)wr(MacRxControl,(rd(MacRxControl)&~MacRxEnable)|rxGate.enable);
  state.rxGateStopReturned=rd(RxCtrl);state.rxGateControlReturned=rd(MacRxControl);
  state.rxGateRestored=(state.rxGateStopReturned&RxStop)==rxGate.stop&&
      (state.rxGateControlReturned&MacRxEnable)==rxGate.enable&&!violated;
  state.rxGateLastLoanCycles=cycles()-rxGate.start;
  rxGate.active=false;++state.rxGateRestoreCount;
  if(!state.rxGateRestored){++state.rxGateRestoreFailures;++state.rxGateFailures;}
  return state.rxGateRestored;
}
static void gateRestoreFault() {
  ++state.restoreFailures;radioFault=true;state.ready=false;state.radioRestored=false;
  lastValid=result.valid=false;lastWords=0;result.radioRestoreOK=false;
  result.code=IqStatus::RadioRestore;state.lastError="rx_gate_restore";
}
static void invalidate(IqStatus code,const char *error) {
  lastValid=false;lastWords=0;result={};result.code=code;
  result.radioRestoreOK=!radioFault;state.lastError=error;
}
static void recordMismatch(uint32_t index,uint32_t actual,uint32_t expected,uint32_t mask=0xFFFFFFFFu) {
  if(((actual^expected)&mask)==0)return;
  if(state.restoreMismatchIndex==0xFFFFFFFFu) {
    state.restoreMismatchIndex=index;state.restoreExpected=expected;
    state.restoreObserved=actual;state.restoreMask=mask;
  }
}
static bool snapshot() {
  if((rd(PbusStat)&0x80000000u)||(rd(PbusCmd)&2u)) {result.code=IqStatus::Busy;state.lastError="pbus_busy";return false;}
  saved.ctrl=rd(Ctrl);saved.layout=rd(Layout);saved.pbusCmd=rd(PbusCmd);saved.rxCtrl=rd(RxCtrl);
  if(saved.ctrl&(Arm|Pulse)) {result.code=IqStatus::Busy;state.lastError="capture_engine_busy";return false;}
  saved.pbus[0]=pbusRead(2,1);saved.pbus[1]=pbusRead(3,1);saved.pbus[2]=pbusRead(3,2);
  for(uint8_t i=0;i<3;i++)state.beforePbus[i]=saved.pbus[i];
  state.originalPbusAutomatic=(saved.pbusCmd&1u)==0;
  ++state.borrowCount;state.radioRestored=false;
  state.restoreMismatchIndex=0xFFFFFFFFu;state.restoreExpected=0;state.restoreObserved=0;state.restoreMask=0;
  return true;
}
// The estimator retains normal RX routing. BANK0 uses the qualified V4 mux
// and sample layout. Both expose V4's same five RF steps and six VGA steps.
static bool applyProfile(bool estimator) {
  wr(RxCtrl,rd(RxCtrl)|RxStop);
  wr(PbusCmd,rd(PbusCmd)|1u);
  const uint16_t coarse=gainCoarse(state.gain);
  const uint16_t fine=uint16_t((estimator?(saved.pbus[2]&0x1C7u):6u) |
                               (uint16_t(state.gain%6u)<<3));
  if(!estimator&&!pbusWrite(2,1,0x1C6u))return false;
  if(!pbusWrite(3,1,coarse)||!pbusWrite(3,2,fine))return false;
  if(!estimator)wr(Layout,0x03020100u);
  state.profile=(estimator||(pbusRead(2,1)==0x1C6u&&rd(Layout)==0x03020100u))&&
                pbusRead(3,1)==coarse&&pbusRead(3,2)==fine;
  return state.profile;
}
static bool restoreRadio() {
  bool ok=true;
  wr(Ctrl,rd(Ctrl)&~Arm);
  if(rd(Ctrl)&Arm) {
    recordMismatch(0,rd(Ctrl),saved.ctrl,Arm);
    state.radioRestored=false;++state.restoreFailures;radioFault=true;return false;
  }
  // Preserve normal MAC/debug routing before Wi-Fi resumes. Never call
  // pbus_workmode(), which has SDK MAC callbacks in addition to register writes.
  wr(Ctrl,saved.ctrl&~(Arm|Done|Pulse));wr(Layout,saved.layout);
  wr(PbusCmd,rd(PbusCmd)|1u);
  if(!pbusWrite(2,1,saved.pbus[0]))ok=false;
  if(!pbusWrite(3,1,saved.pbus[1]))ok=false;
  if(!pbusWrite(3,2,saved.pbus[2]))ok=false;
  wr(RxCtrl,saved.rxCtrl);wr(PbusCmd,saved.pbusCmd&~2u);
  recordMismatch(0,rd(Ctrl),saved.ctrl,~Done);
  recordMismatch(1,rd(Layout),saved.layout);
  recordMismatch(2,rd(RxCtrl),saved.rxCtrl);
  recordMismatch(3,rd(PbusCmd),saved.pbusCmd);
  state.afterPbus[0]=pbusRead(2,1);state.afterPbus[1]=pbusRead(3,1);state.afterPbus[2]=pbusRead(3,2);
  // In AUTO mode these values are hardware state, not fixed writable controls.
  // A prior100ms no-write hold already showed STA PBUS2/1 varying1FE->1F4
  // while its WPA/TCP association remained intact. Log them, do not invent a
  // static readback assertion. When returning to DEBUG, exact values do apply.
  if(!state.originalPbusAutomatic)for(uint8_t i=0;i<3;i++)recordMismatch(4u+i,state.afterPbus[i],saved.pbus[i]);
  if(state.restoreMismatchIndex!=0xFFFFFFFFu)ok=false;
  ++state.restoreCount;state.radioRestored=ok;
  if(!ok) {++state.restoreFailures;radioFault=true;}
  return ok;
}
static uint32_t hashWords(uint16_t n) {
  return FastCrc32::digestWordsLE(iqStorage.words,n);
}

static uint8_t analogRead(uint8_t block,uint8_t host,uint8_t reg) {
  using Fn=uint32_t(*)(uint32_t,uint32_t,uint32_t);
  return uint8_t(reinterpret_cast<Fn>(0x40007268u)(block,host,reg));
}
static bool fineReadback(uint8_t xtal,uint16_t baseMHz,int32_t offset) {
  ram_rfpll_set_freq(int(baseMHz),int(xtal),int(offset),state.fineExpected);
  for(uint8_t i=0;i<3;i++)state.fineObserved[i]=analogRead(0x63,0,uint8_t(3u+i));
  state.fineCalibrationDone=(analogRead(0x62,1,7)&0x98u)==0x80u;
  return state.fineCalibrationDone&&!memcmp(state.fineExpected,state.fineObserved,3);
}
static void readHomeDivider(uint8_t bytes[3],bool &calibrationDone) {
  for(uint8_t i=0;i<3;i++)bytes[i]=analogRead(0x63,0,uint8_t(3u+i));
  calibrationDone=(analogRead(0x62,1,7)&0x80u)!=0;
}
static bool snapshotHomeDivider() {
  const int16_t before=phy_freq_offset;
  readHomeDivider(state.homeBefore,state.homeBeforeCalibrationDone);
  state.nativeOffsetBefore=phy_freq_offset;
  memcpy(state.homeExpected,state.homeBefore,3);
  state.homeReturnVerified=false;state.homeOracleUsed=false;
  return before==state.nativeOffsetBefore&&state.homeBeforeCalibrationDone;
}
static bool verifyHomeDivider() {
  readHomeDivider(state.homeObserved,state.homeCalibrationDone);
  state.nativeOffsetAfter=phy_freq_offset;
  state.homeOracleUsed=false;
  memcpy(state.homeExpected,state.homeBefore,3);
  // Native zero-CFO table and policy gates are not interchangeable with a
  // guessed generic oracle. This initial experiment accepts only exact saved
  // physical-divider return while the native correction remains unchanged.
  state.homeReturnVerified=state.nativeOffsetAfter==state.nativeOffsetBefore&&
      state.homeCalibrationDone&&!memcmp(state.homeExpected,state.homeObserved,3);
  return state.homeReturnVerified;
}

bool memoryLayoutValid() {
  state.dataAddress=uint32_t(uintptr_t(&iqStorage.words[0]));
  state.guardAddress=uint32_t(uintptr_t(&iqStorage.guard[0]));
  state.bssStart=uint32_t(uintptr_t(&_bss_start));
  state.memoryLayoutOK=uintptr_t(&_data_start)==Base
      &&uintptr_t(&iqStorage.words[0])==Base
      &&uintptr_t(&iqStorage.guard[0])==Base+0x2000u
      &&uintptr_t(&_bss_start)>=Base+sizeof(iqStorage);
  return state.memoryLayoutOK;
}
bool verifyBufferHash() {
  ++state.bufferHashChecks;
  if(!lastValid||hashWords(lastWords)!=state.bufferHash) {++state.bufferHashFailures;return false;}
  return true;
}


// Retain the timing-critical instructions of CartoRF. The integration result
// is signed. Its bits 9..16 become one signed byte on the wire.
// Capture phase is local board time, independent of host command latency.
// Project the SDK microsecond grid onto CCOUNT before entering the RF guard.
// This is a best effort software trigger target, not an ADC timestamp or a
// shared reference between boards. Disabled mode introduces no wait.
struct Trigger {
  int targetUs;               // -1 disabled, otherwise 0..999
  uint32_t anchor,waitCycles;
};
static Trigger trigger;

static bool configurePhase(int phase){
  trigger={-1,0,0};
  if(phase==-1)return true;
  if(phase<0||phase>999)return false;
  for(unsigned attempt=0;attempt<3;++attempt){
    const uint32_t before=cycles();
    const uint64_t us=micros64();
    const uint32_t elapsed=cycles()-before;
    // Discard a reference timestamp interrupted by a long SDK callback.
    if(elapsed>320u)continue;
    const uint32_t offset=(uint32_t(phase)+1000u-uint32_t(us%1000u))%1000u;
    // Midpoint of the timer read, centered within the observed 1 us tick.
    trigger={phase,before+(elapsed>>1)-80u+offset*160u,0};
    return true;
  }
  return false;
}
static inline __attribute__((always_inline)) uint32_t phaseDeadline(){
  const uint32_t now=cycles();
  uint32_t due=trigger.anchor;
  // All RF paths are much shorter than a half CCOUNT period. Signed
  // subtraction also handles a counter wrap between anchor and trigger.
  while(int32_t(due-now)<200)due+=160000u;
  trigger.waitCycles=due-now;
  return due;
}
static inline __attribute__((always_inline)) void alignBank(){
  if(trigger.targetUs<0)return;
  const uint32_t due=phaseDeadline();
  while(int32_t(cycles()-due)<0){}
}

constexpr uint32_t EstCtl=0x6000057cu,SumI=0x600005dcu,SumQ=0x600005e0u;
static inline __attribute__((always_inline)) uint32_t fetchSum(uint32_t addr) {
  uint32_t x;
  asm volatile("l32i %0,%1,0":"=a"(x):"a"(addr):"memory");
  return x;
}
static inline __attribute__((always_inline)) void issueEstimate(uint32_t v) {
  asm volatile("s32i %0,%1,0"::"a"(v),"a"(EstCtl):"memory");
}
static bool IRAM_ATTR __attribute__((noinline,optimize("O2"))) captureEstimator(uint16_t n) {
  const uint32_t orig=rd(EstCtl)&0x7fffffffu;
  if(orig&2u)return false;
  const uint32_t base=(orig&0x7ffa0001u)|29u;
  wr(EstCtl,base);
  const uint32_t start=trigger.targetUs<0?cycles()+200u:phaseDeadline();
  uint32_t due=start;
  for(unsigned j=0;j<n;++j) {
    while(int32_t(cycles()-due)<0){}
    issueEstimate(base|2u);
    asm volatile(".rept 26\nnop\n.endr":::"memory");
    const uint32_t i=fetchSum(SumI),q=fetchSum(SumQ);
    issueEstimate(base);
    iqStorage.words[j]=((i>>9)&255u)|((q>>1)&0xff00u);
    due+=100u;  // 160 MHz / 100 = 1.6 MS/s
  }
  const uint32_t elapsed=cycles()-start;
  wr(EstCtl,orig);
  result.cycles=elapsed;
  return elapsed>=100u*n-110u&&elapsed<=100u*n+110u;
}

static bool IRAM_ATTR captureCurrent(uint16_t n,bool estimator) {
  if(state.busy)return false;
  if(processorStatus()&0x1Fu) {invalidate(IqStatus::BadContext,"not_main_context");return false;}
  state.busy=true;invalidate(IqStatus::NotReady,"not_ready");result.requested=n;
  if(!state.ready||radioFault) {if(radioFault)invalidate(IqStatus::RadioRestore,"previous_restore_failure");state.busy=false;return false;}
  if(n<2u||n>MaxWords) {result.code=IqStatus::BadSize;state.lastError="capture_size";state.busy=false;return false;}
  if(!memoryLayoutValid()) {result.code=IqStatus::MemoryLayout;state.lastError="bank0_layout";state.busy=false;return false;}
  if(!(rd(CpuClock)&1u)) {result.code=IqStatus::WrongClock;state.lastError="cpu_not_160mhz";state.busy=false;return false;}
  if(!stationOK()) {result.code=IqStatus::NotAssociated;state.lastError="station_not_connected";state.busy=false;return false;}
  const uint8_t channel=wifi_get_channel();
  if(channel!=session.homeChannel||!state.retuneVerified) {result.code=IqStatus::RadioInit;state.lastError="logical_home_or_pll_target_mismatch";state.busy=false;return false;}
  state.logicalChannel=channel;
  uint32_t ps;
  if(!awaitMacIdle(true,&ps)) {
    result.code=state.retuneVerified?IqStatus::Busy:IqStatus::RadioInit;
    state.lastError=state.retuneVerified?"mac_busy_before_adc":"retune_changed_before_adc";
    state.busy=false;return false;
  }
  if(sessionRx.active&&!observeSessionRx(6,false)) {
    __asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
    result.code=IqStatus::RadioInit;state.lastError="rx_session_reopened_before_adc";state.busy=false;return false;
  }
  const uint32_t borrowStart=cycles();
  const bool haveSnapshot=snapshot();
  if(haveSnapshot) {
    bool profileEntered=false;
    const bool gateReady=beginRxGate();
    if(!gateReady) {result.code=IqStatus::Busy;state.lastError="rx_gate_not_idle";}
    else {
      profileEntered=true;
      if(!applyProfile(estimator)) {result.code=IqStatus::ProfileMismatch;state.lastError="capture_profile";}
      else {
        if(estimator) {
          const uint32_t settle=cycles();
          while(uint32_t(cycles()-settle)<220u*160u){}
        }
        bool modeOK=mixerIs(DirectMode);
        if(modeOK&&session.divided) {
          modeOK=setMixer(LowMode);
          const uint32_t settle=cycles();
          while(uint32_t(cycles()-settle)<3000u*160u){}
          modeOK=modeOK&&mixerIs(LowMode);
        }
        if(!modeOK) {result.code=IqStatus::RadioInit;state.lastError="mixer_readback";}
        else if(estimator) {
          result.sequence=++sequence;
          if(captureEstimator(n)) {
            result.code=IqStatus::Ok;result.valid=true;lastWords=n;state.lastError="none";
          } else {result.code=IqStatus::Timeout;state.lastError="estimator_busy_or_late";}
        } else {
          wr(Ctrl,rd(Ctrl)&~Arm);
          if(rd(Ctrl)&Arm) {result.code=IqStatus::DisarmFailed;state.lastError="capture_disarm";}
          else {
            // Original supplied-v6 sentinels, guard, arm/pulse/count validation.
            result.sequence=++sequence;
            const uint32_t sentinel=0x5AA50000u^((sequence&0xFFFu)<<4);
            for(unsigned i=0;i<MaxWords;i++)wr(Base+i*4u,sentinel^i);
            for(unsigned i=0;i<GuardWords;i++)iqStorage.guard[i]=0xCAFE0000u^sequence^i;
            // Wait before arming. Keep the original arm-to-pulse interval.
            alignBank();
            wr(Ctrl,(uint32_t(n)+1u)|0x8000u);wr(Ctrl,rd(Ctrl)|Arm);
            const uint32_t armed=rd(Ctrl),start=cycles();
            wr(Ctrl,rd(Ctrl)|Pulse);wr(Ctrl,rd(Ctrl)&~Pulse);
            uint32_t done=rd(Ctrl);bool sawLow=!(armed&Done)||!(done&Done);
            while(!(done&Done)&&uint32_t(cycles()-start)<TimeoutCycles) {sawLow=true;done=rd(Ctrl);}
            const uint32_t elapsed=cycles()-start,status=rd(IqStatusReg);
            wr(Ctrl,rd(Ctrl)&~Arm);const uint32_t after=rd(Ctrl);
            result.armed=armed;result.done=done;result.status=status;result.after=after;
            result.cycles=elapsed;result.sawLow=sawLow;
            for(unsigned i=0;i<n;i++) {
              result.changed+=iqStorage.words[i]!=(sentinel^i);
            }
            for(unsigned i=n;i<MaxWords;i++)result.beyond+=rd(Base+i*4u)!=(sentinel^i);
            for(unsigned i=0;i<GuardWords;i++)result.guards+=iqStorage.guard[i]!=(0xCAFE0000u^sequence^i);
            if(after&Arm) {result.code=IqStatus::DisarmFailed;state.lastError="capture_disarm";}
            else if(!(done&Done)) {result.code=IqStatus::Timeout;state.lastError="capture_timeout";}
            else if(!sawLow) {result.code=IqStatus::StaleDone;state.lastError="capture_stale_done";}
            else if(((status>>16)&0x3FFFu)!=uint32_t(n)+1u||(status&0x3FFFu)!=n) {result.code=IqStatus::CountMismatch;state.lastError="capture_count";}
            else if(result.beyond||result.guards) {result.code=IqStatus::Overrun;state.lastError="capture_overrun";}
            else if(result.changed!=n) {result.code=IqStatus::NotWritten;state.lastError="capture_not_written";}
            else {result.code=IqStatus::Ok;result.valid=true;lastWords=n;state.lastError="none";}
          }
        }
      }
      // No SDK call, yield or transport is allowed while the divider is E6.
      const bool direct=ensureDirect();
      // Establish the raw-word reference hash while the SDK still cannot run.
      // Later verifyBufferHash calls can then detect a clobber during restore,
      // TCP transmission, yield, or any other Wi-Fi activity.
      if(result.valid) {result.hash=hashWords(lastWords);state.bufferHash=result.hash;}
      const bool restored=restoreRadio()&&direct;
      result.radioRestoreOK=restored;
      if(!restored) {
        radioFault=true;state.radioRestored=false;result.code=IqStatus::RadioRestore;
        result.valid=false;state.lastError=direct?"radio_restore":"mixer_restore";
      }
    }
    const bool gateRestored=endRxGate();
    if(!profileEntered){state.radioRestored=gateRestored;result.radioRestoreOK=gateRestored;++state.restoreCount;}
    if(!gateRestored)gateRestoreFault();
  }
  state.borrowCycles=cycles()-borrowStart;
  __asm__ volatile("wsr.ps %0\n\trsync"::"a"(ps):"memory");
  lastValid=result.valid&&result.radioRestoreOK;
  if(lastValid&&!verifyBufferHash()) {
    lastValid=false;result.valid=false;result.code=IqStatus::Overrun;
    state.lastError="buffer_changed_on_wifi_return";
  }
  if(!lastValid)lastWords=0;
  state.busy=false;return lastValid;
}

static bool sameSessionContext(bool homeRequired) {
  if(wifi_get_opmode()!=session.mode||!stationOK())return false;
  if(homeRequired&&wifi_get_channel()!=session.homeChannel)return false;
  if(!session.online)return true;
  uint8_t own[6];ip_info network={};
  if(!wifi_get_macaddr(STATION_IF,own)||memcmp(own,session.ownMac,6))return false;
  const uint8_t *bssid=WiFi.BSSID();
  if(!bssid||memcmp(bssid,session.bssid,6))return false;
  if(!wifi_get_ip_info(STATION_IF,&network))return false;
  return network.ip.addr==session.ip&&network.netmask.addr==session.netmask&&network.gw.addr==session.gateway;
}

static bool prepareWindow(uint32_t pllKHz,uint16_t n) {
  if(state.busy)return false;
  if(processorStatus()&0x1Fu) {invalidate(IqStatus::BadContext,"not_main_context");return false;}
  if(!session.active) {invalidate(IqStatus::BadContext,"no_capture_session");return false;}
  if(!state.ready||radioFault) {invalidate(radioFault?IqStatus::RadioRestore:IqStatus::NotReady,
      radioFault?"previous_restore_failure":"not_ready");return false;}
  if(n<2u||n>MaxWords) {invalidate(IqStatus::BadSize,"capture_size");return false;}
  if(!sameSessionContext(false)) {invalidate(IqStatus::NotAssociated,"session_context_changed");return false;}
  if(!mixerIs(DirectMode)) {invalidate(IqStatus::RadioInit,"mixer_not_direct");return false;}
  // Input is the physical PLL frequency even for E6. Round signed fractional
  // MHz to the native Q10 step. Do not multiply by 6/5 a second time here.
  const uint16_t baseMHz=uint16_t((pllKHz+500u)/1000u);
  const int32_t scaled=(int32_t(pllKHz)-int32_t(baseMHz)*1000)*1024;
  const int32_t offset=(scaled+(scaled<0?-500:500))/1000;
  state.pllBaseMHz=baseMHz;state.offset1024=offset;
  state.logicalChannel=wifi_get_channel();
  state.retuneNeeded=true;
  state.retuneVerified=false;state.retuneCycles=0;state.fineCalibrationDone=false;
  memset(state.fineExpected,0,sizeof(state.fineExpected));memset(state.fineObserved,0,sizeof(state.fineObserved));
  if(!awaitMacIdle(false)) {invalidate(IqStatus::Busy,"mac_busy_before_pll_retune");return false;}
  if(!observeSessionRx(2,true)) {invalidate(IqStatus::UnsupportedRetune,"rx_session_before_pll");return false;}
  const uint8_t xtal=chip6_phy_init_ctrl[1];
  if(xtal>2u) {invalidate(IqStatus::RadioInit,"xtal_selector");return false;}
  state.busy=true;++state.retuneCount;++state.pllProgramCount;const uint32_t start=cycles();
  // The SDK logical channel deliberately stays HOME. Program the native PLL
  // helper for every physical target, including a channel center/offset0.
  session.fineDirty=true;session.fineActive=true;
  set_rf_freq_offset(int(xtal),int(baseMHz),int(offset));
  const uint32_t settle=cycles();
  while(uint32_t(cycles()-settle)<150u*160u){}
  bool setOK=observeSessionRx(5,false);
  setOK=setOK&&fineReadback(xtal,baseMHz,offset);
  state.retuneCycles=cycles()-start;state.busy=false;
  state.retuneVerified=setOK&&wifi_get_channel()==session.homeChannel&&sameSessionContext(false);
  if(!state.retuneVerified) {++state.pllVerificationFailures;invalidate(IqStatus::RadioInit,"physical_pll_target_not_verified");return false;}
  return true;
}
} // anonymous namespace


// Begin in the foreground with STA awake. Online PM notification and final
// PM clear are managed by the sketch. Always call end(), even on failure.
bool begin(bool online) {
  if(state.busy||session.active)return false;
  if(processorStatus()&0x1Fu) {invalidate(IqStatus::BadContext,"not_main_context");return false;}
  state.ready=false;session.online=online;
  invalidate(IqStatus::NotReady,"none");
  if(radioFault) {invalidate(IqStatus::RadioRestore,"previous_restore_failure");return false;}
  if(!memoryLayoutValid()) {invalidate(IqStatus::MemoryLayout,"bank0_layout");return false;}
  if(!(rd(CpuClock)&1u)) {invalidate(IqStatus::WrongClock,"cpu_not_160mhz");return false;}
  if(wifi_get_opmode()!=STATION_MODE||!stationOK()) {
    invalidate(IqStatus::NotAssociated,"station_not_connected");return false;
  }
  session.homeChannel=wifi_get_channel();session.mode=wifi_get_opmode();
  if(session.homeChannel<1u||session.homeChannel>11u) {invalidate(IqStatus::RadioInit,"home_channel");return false;}
  if(!mixerIs(DirectMode)) {invalidate(IqStatus::RadioInit,"mixer_not_direct");return false;}
  if(online) {
    ip_info network={};const uint8_t *bssid=WiFi.BSSID();
    if(!wifi_get_ip_info(STATION_IF,&network)||!wifi_get_macaddr(STATION_IF,session.ownMac)||!bssid) {
      invalidate(IqStatus::RadioInit,"home_context");return false;
    }
    memcpy(session.bssid,bssid,6);
    session.ip=network.ip.addr;session.netmask=network.netmask.addr;session.gateway=network.gw.addr;
  }
  session.fineDirty=session.fineActive=false;
  session.savedRetuneControl=rd(RetuneControl)&RetuneControlMask;
  state.savedRetuneControl=session.savedRetuneControl;
  state.returnedRetuneControl=session.savedRetuneControl;
  state.nativeOffsetBefore=phy_freq_offset;state.nativeOffsetAfter=phy_freq_offset;
  session.active=true;state.apChannel=session.homeChannel;
  state.rfRestoreVerified=false;state.retuneRestoreCycles=0;
  state.rxSessionRestored=true;state.expectedHomeRxReopen=false;
  if(!snapshotHomeDivider()) {
    const bool safe=sameSessionContext(true);session.active=false;
    state.rfRestoreVerified=safe;state.radioRestored=safe&&!radioFault;
    invalidate(IqStatus::Busy,"home_pll_not_stable");return false;
  }
  const uint32_t unsupportedBefore=state.rxSessionUnsupported;
  if(!acquireSessionRx()) {
    const char *error=state.lastError;
    const bool gateRestored=sessionRx.active?releaseSessionRx():state.rxSessionRestored;
    const bool safe=gateRestored&&sameSessionContext(true);
    session.active=false;state.rfRestoreVerified=safe;state.radioRestored=safe&&!radioFault;
    if(!safe) {
      ++state.restoreFailures;radioFault=true;state.ready=false;
      invalidate(IqStatus::RadioRestore,"rx_session_acquire_cleanup_failed");
    } else invalidate(state.rxSessionUnsupported!=unsupportedBefore?IqStatus::UnsupportedRetune:IqStatus::Busy,error);
    return false;
  }
  state.ready=true;
  return true;
}

// The only short or odd-length blocks accepted are legacy BANK0 packets.
// For zoom the final BANK0 words stay in place until after end() and PM0.
bool window(uint32_t pllKHz,bool ratio56,uint8_t gain,bool estimator,uint16_t n,uint8_t* out,
            bool legacy=false,bool zoom=false,bool bank8=false,int phase=-1) {
  if((!out&&!zoom)||n<2||n>MaxWords||((!legacy||estimator)&&(n<256u||(n&(n-1u))))||
      (zoom&&estimator)) {
    invalidate(IqStatus::BadSize,"capture_size_or_buffer");return false;
  }
  if(pllKHz<2050000u||pllKHz>3200000u||gain>29u) {
    invalidate(IqStatus::UnsupportedRetune,"pll_or_gain_range");return false;
  }
  state.gain=gain;session.divided=ratio56;
  if(!prepareWindow(pllKHz,n))return false;
  if(!configurePhase(phase)){invalidate(IqStatus::Busy,"phase_reference_busy");return false;}
  if(!captureCurrent(n,estimator))return false;
  if(zoom)return true;
  if(estimator) {
    for(unsigned j=0;j<n;++j) {
      const uint32_t w=iqStorage.words[j];
      *out++=uint8_t(w);*out++=uint8_t(w>>8);
    }
  } else if(bank8) {
    // The same BANK0 conversion and A - jB convention as CAP20. Send the
    // upper eight bits of each signed 10-bit component, A first, B second.
    for(unsigned j=0;j<n;++j){
      const uint32_t w=iqStorage.words[j];
      *out++=uint8_t(w>>2);*out++=uint8_t(w>>12);
    }
  } else {
    for(unsigned j=0;j+1<n;j+=2) {
      const uint32_t a=iqStorage.words[j]&0xfffffu,b=iqStorage.words[j+1]&0xfffffu;
      *out++=uint8_t(a);*out++=uint8_t(a>>8);*out++=uint8_t((a>>16)|(b<<4));
      *out++=uint8_t(b>>4);*out++=uint8_t(b>>12);
    }
    if(n&1u){
      const uint32_t a=iqStorage.words[n-1]&0xfffffu;
      *out++=uint8_t(a);*out++=uint8_t(a>>8);*out++=uint8_t(a>>16);
    }
  }
  if(!verifyBufferHash()) {invalidate(IqStatus::Overrun,"buffer_changed_during_pack");return false;}
  return true;
}

bool end() {
  if(!session.active)return !radioFault;
  if(state.busy||(processorStatus()&0x1Fu)) {
    state.rfRestoreVerified=false;++state.retuneRestoreFailures;++state.restoreFailures;
    radioFault=true;state.ready=false;state.radioRestored=false;
    lastValid=result.valid=false;lastWords=0;result.radioRestoreOK=false;
    result.code=IqStatus::RadioRestore;state.lastError="invalid_restore_context";
    return false;  // Remain active: a later foreground call may attempt cleanup.
  }
  // Observe only: never wait/yield away from the AP for a queued frame.
  // Software backlog alone does not invalidate a verified return home.
  const bool homeAdmission=macObservedIdle();
  if(!homeAdmission)++state.macHomeBusyObservations;
  state.busy=true;
  const uint32_t start=cycles();
  const bool leaseBeforeHome=observeSessionRx(8,true);
  const bool direct=ensureDirect();
  // Even after a failed window, always attempt to return to the saved home.
  // This is unconditional, including an unchanged logical channel. It is the
  // LAST frequency API operation: the SDK reinstates its own native CFO/AFC.
  // Calling fine(home,0) afterwards would incorrectly erase that correction.
  const bool setOK=wifi_set_channel(session.homeChannel);
  // Native home cleanup is the intentional end of the closed-RX interval.
  // With native bit25 set, this public call legitimately wakes/reopens RX.
  // Do not classify that cleanup transition as a hidden mid-session reopen.
  ++state.rxSessionChecks;state.rxSessionLastStage=9;
  state.rxSessionLastControl=rd(MacRxControl);
  state.expectedHomeRxReopen=(state.rxSessionLastControl&MacRxEnable)!=0;
  if(session.fineDirty)wr(RetuneControl,(rd(RetuneControl)&~RetuneControlMask)|session.savedRetuneControl);
  state.returnedRetuneControl=rd(RetuneControl)&RetuneControlMask;
  state.nativeOffsetAfter=phy_freq_offset;
  const bool physicalHome=verifyHomeDivider()&&direct&&mixerIs(DirectMode);
  const bool gateRestored=releaseSessionRx();
  state.retuneRestoreCycles=cycles()-start;
  const bool leaseOK=leaseBeforeHome&&!sessionRx.broken;
  const bool restored=setOK&&physicalHome&&sameSessionContext(true)&&gateRestored&&
      (!session.fineDirty||state.returnedRetuneControl==session.savedRetuneControl);
  session.fineActive=session.fineDirty=false;
  session.active=false;state.busy=false;state.rfRestoreVerified=restored;
  if(!restored) {
    ++state.retuneRestoreFailures;++state.restoreFailures;
    radioFault=true;state.ready=false;state.radioRestored=false;
    lastValid=result.valid=false;lastWords=0;result.radioRestoreOK=false;
    result.code=IqStatus::RadioRestore;state.lastError="sdk_home_restore_failed";
    return false;
  }
  if(!leaseOK) {
    lastValid=result.valid=false;lastWords=0;result.code=radioFault?IqStatus::RadioRestore:IqStatus::RadioInit;
    state.lastError="rx_session_lease_violated";result.radioRestoreOK=!radioFault;state.radioRestored=!radioFault;
    return false;
  }
  result.radioRestoreOK=result.radioRestoreOK&&!radioFault;
  state.radioRestored=result.radioRestoreOK;
  if(lastValid&&!verifyBufferHash()) {
    lastValid=result.valid=false;lastWords=0;result.code=IqStatus::Overrun;
    state.lastError="buffer_changed_on_home_return";
    return false;
  }
  return !radioFault;
}
const char* error() {return state.lastError?state.lastError:"none";}
bool fault() {return radioFault;}

struct WindowInfo {
  uint32_t pllKHz,ratio,captureCycles,borrowCycles,crc;
};
// The conversion is qualified for 26 MHz only. Read the actual divider,
// already compared to the native SDK result, and the verified mixer mode.
// This is a PLL readback, not a measurement of crystal error or RF response.
static bool hasReadback(){return chip6_phy_init_ctrl[1]==1;}
static WindowInfo lastWindow(){
  const uint8_t *d=state.fineObserved;
  const uint32_t word=(uint32_t(d[0])<<16)|(uint32_t(d[1])<<8)|d[2];
  const uint32_t khz=hasReadback()?uint32_t(((uint64_t(word)+2097152u)*78000u+131072u)>>18):0;
  // captureCurrent succeeds only after readback of C6 or E6, respectively.
  return {khz,session.divided?5u:1u,result.cycles,state.borrowCycles,0};
}
static int phaseTargetUs(){return result.sequence?trigger.targetUs:-1;}
static uint32_t phaseWaitCycles(){return result.sequence?trigger.waitCycles:0;}
static const BorrowStatus& status(){return state;}
static const IqResult& lastResult(){return result;}
static bool intact(uint32_t n){return n&&n==lastWords&&lastValid&&verifyBufferHash();}
} // namespace R8
