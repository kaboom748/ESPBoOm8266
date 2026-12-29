// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <EEPROM.h>
#include <stddef.h>
#include <base64.h>
extern "C" {
#include <osapi.h>
}
namespace V8 {
struct Config {
  uint32_t magic;
  uint8_t key[16];
  char ssid[33], pass[65];
  uint8_t join, fixed;
  uint32_t ip, gw, mask, dns, crc;
};
static Config cfg;
static bool configOK;
// Keep the original Config layout and CRC intact. A missing or damaged
// extension disables the optional trim and leaves the network profile alone.
struct Trim { uint32_t magic; int32_t ppm10; uint32_t crc; };
static Trim trim;
static constexpr size_t eepromBytes=sizeof(Config)+sizeof(Trim);
static bool validTrim(const Trim& t){
  return t.magic==0x38504c4c && t.ppm10>=-1500 && t.ppm10<=1500 &&
         t.crc==FastCrc32::digest(&t,offsetof(Trim,crc));
}
static uint32_t checksum(const Config& c) {
  return FastCrc32::digest(&c,offsetof(Config,crc));
}
static bool save(Config& next,const Trim& correction=trim) {
  next.magic=0x38082666;
  next.crc=checksum(next);
  EEPROM.begin(eepromBytes);
  EEPROM.put(0,next);
  EEPROM.put(sizeof(Config),correction);
  const bool wrote=EEPROM.commit();
  EEPROM.end();
  if(!wrote)return false;
  Config check={};Trim t={};
  EEPROM.begin(eepromBytes); EEPROM.get(0,check); EEPROM.get(sizeof(Config),t); EEPROM.end();
  if(memcmp(&check,&next,sizeof(next))||memcmp(&t,&correction,sizeof(t)))return false;
  cfg=next;trim=t;
  return configOK=true;
}
static bool resetSettings(bool rotate) {
  Config c={};
  if(rotate) {
    if(os_get_random(c.key,sizeof(c.key))!=0)return false;
  } else memcpy(c.key,cfg.key,16);
  return save(c,rotate?Trim{}:trim);
}
static bool loadSettings() {
  if(ESP.getFlashChipRealSize()!=ESP.getFlashChipSize())return false;
  Config c={};
  EEPROM.begin(eepromBytes); EEPROM.get(0,c); EEPROM.get(sizeof(Config),trim); EEPROM.end();
  if(!validTrim(trim))trim={};
  if(c.magic!=0x38082666 || c.crc!=checksum(c) || c.ssid[32] || c.pass[64])
    return resetSettings(true);
  cfg=c;return configOK=true;
}
static void getKey(char out[33]) {
  for(unsigned i=0;i<16;i++)sprintf(out+i*2,"%02x",cfg.key[i]);
}
static bool validKey(const char* s) {
  if(!configOK || strlen(s)!=32)return false;
  char wanted[33];getKey(wanted);
  unsigned mismatch=0;
  for(int i=0;i<32;i++)mismatch|=tolower(s[i])^wanted[i];
  return !mismatch;
}
static bool number(const char* s,uint32_t &v) {
  if(!s || !*s)return false;
  v=0;
  while(*s) {
    if(*s<'0'||*s>'9'||v>100000000u)return false;
    v=v*10+(*s++-'0');
  }
  return true;
}
// Require canonical padded base64 to keep spaces and UTF-8 outside the ASCII tokenizer.
static bool decode(const char* s,char* out,size_t cap) {
  if(!*s || strlen(s)%4)return false;
  uint32_t bits=0; unsigned n=0,count=0;
  for(const char* p=s;*p && *p!='=';p++) {
    const char* a="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const char* q=strchr(a,*p); if(!q)return false;
    bits=(bits<<6)|unsigned(q-a); n+=6;
    if(n>=8) {
      n-=8; const uint8_t byte=bits>>n;
      if(!byte || count+1>=cap)return false;
      out[count++]=char(byte);
    }
  }
  out[count]=0;
  return count && base64::encode((const uint8_t*)out,count)==s;
}
static bool parseConfig(char** a,int count,Config& c) {
  if(count!=5 && count!=9)return false;
  c={};memcpy(c.key,cfg.key,16);
  if(!decode(a[1],c.ssid,sizeof(c.ssid)))return false;
  if(!strcmp(a[2],"-")) {
    if(!cfg.ssid[0]||strcmp(c.ssid,cfg.ssid))return false;
    memcpy(c.pass,cfg.pass,sizeof(c.pass));
  } else if(strcmp(a[2],".")) {
    if(!decode(a[2],c.pass,sizeof(c.pass)) || strlen(c.pass)<8)return false;
    if(strlen(c.pass)==64)for(int i=0;i<64;i++)if(!isxdigit(c.pass[i]))return false;
  }
  if(strcmp(a[3],"0") && strcmp(a[3],"1"))return false;
  c.join=a[3][0]-'0';
  if(count==5)return !strcmp(a[4],"DHCP");
  if(strcmp(a[4],"STATIC"))return false;
  IPAddress ip,gw,mask,dns;
  if(!ip.fromString(a[5])||!gw.fromString(a[6])||!mask.fromString(a[7])||!dns.fromString(a[8]))return false;
  c.fixed=1;c.ip=ip;c.gw=gw;c.mask=mask;c.dns=dns;
  uint32_t hosts=~ntohl(c.mask);
  if(!c.mask || hosts<3 || (hosts&(hosts+1u)) || !ip[0] || ip[0]==127 || ip[0]>=224)return false;
  auto unicast=[&](uint32_t v){return (v&~c.mask)!=0 && (v&~c.mask)!=~c.mask;};
  return unicast(c.ip) && (!c.gw || (unicast(c.gw)&&c.gw!=c.ip&&(c.ip&c.mask)==(c.gw&c.mask)));
}
} // V8
