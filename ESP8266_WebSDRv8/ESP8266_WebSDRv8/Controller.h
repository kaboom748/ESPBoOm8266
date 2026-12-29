// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace V8 {
static NetworkWebSocketLink link(81);
static WiFiEventHandler joined,left,gotIP;
static constexpr uint32_t serialSpeed=1500000;
static bool pushing;
static uint32_t pace,sequence,wsEpoch,authDeadline,nextAttempt,lastRx;
static bool authenticated,needsClose,joinWanted,connecting,settle,running;
static uint32_t retries;
static uint8_t reason,joinTries;
static uint32_t offlineAt,earlyRetry;
static const char* yn(bool v){return v?"true":"false";}
static bool online(){return WiFi.status()==WL_CONNECTED && wifi_station_get_connect_status()==STATION_GOT_IP;}
static bool due(uint32_t time){return int32_t(millis()-time)>=0;}
struct Stats {
  uint32_t boot,requests,captures,windows,failures,sendErrors,busy;
  uint32_t joins,disconnects,guardErrors,allocationErrors,previews,authFailures;
  uint32_t sweeps,sweepFailures,lastSweep,lastBytes,lastSweepUs,lastUs;
};
static Stats metrics;
// Separate legacy tuning controls from the last valid physical window.
static uint32_t lastPll, lastRatio, lastGain;
static bool availableRF(){
  return !R8::fault()&&(online()?(wifi_get_channel()>=1&&wifi_get_channel()<=11&&P8::ready()):!settle&&!connecting);
}
static void printCounters(Print& p){
  const auto& r=R8::status();
  const auto& pm=P8::PowerSaveControl::stats();
  const auto& ws=link.stats();
  p.printf("\"boot\":%u,\"requests\":%u,\"captures\":%u,\"windows\":%u,\"failures\":%u,\"busy\":%u,",
    metrics.boot,metrics.requests,metrics.captures,metrics.windows,metrics.failures,metrics.busy);
  p.printf("\"sendErrors\":%u,\"restoreFailures\":%u,\"pllFailures\":%u,\"guardErrors\":%u,\"allocationErrors\":%u,",
    metrics.sendErrors,r.restoreFailures,r.pllVerificationFailures,metrics.guardErrors,metrics.allocationErrors);
  p.printf("\"reconnects\":%u,\"disconnects\":%u,\"authFailures\":%u,\"previews\":%u,\"pmRetries\":%u,\"pmFailures\":%u,",
    metrics.joins?metrics.joins-1:0,metrics.disconnects,metrics.authFailures,metrics.previews,pm.retries,pm.failures);
  p.printf("\"wsTxErrors\":%u,\"wsRxOverflow\":%u,\"wsConnects\":%u,\"seq\":%u,\"lastUs\":%u",
    ws.txErrors,ws.rxOverflow,ws.connects,sequence,metrics.lastUs);
}
// A small independent read-only status listener. No HTML, credentials,
// network configuration, control verbs or mutable reset endpoint.
namespace Health {
static WiFiServer server(80);
static WiFiClient client;
static bool listening,active,cr;
static uint32_t expiry;
static unsigned total,used,lines,route;
static char first[48];
static void closeClient(){
  if(active)client.stop(5);
  active=false;
}
static void stop(){
  closeClient();
  if(listening)server.close();
  listening=false;
}
static void respond(){
  char body[384];
  if(route==1){
    snprintf(body,sizeof(body),
      "{\"boot\":%u,\"assoc\":%u,\"disconnect\":%u,\"channel\":%u,\"fault\":%u,\"captureReady\":%u,"
      "\"rxProtocol\":1,\"pm0Pending\":%u,\"captures\":%u,\"failures\":%u,\"retries\":%u,\"sdk\":\"%s\"}\n",
      metrics.boot,metrics.joins,metrics.disconnects,wifi_get_channel(),unsigned(R8::fault()),
      unsigned(availableRF()),unsigned(P8::phase==P8::Phase::Recover),metrics.captures,
      metrics.failures,retries,system_get_sdk_version());
  }else if(route==2){
    snprintf(body,sizeof(body),"%s\n%s\n",ESP.getResetReason().c_str(),ESP.getResetInfo().c_str());
  }else strcpy(body,"Not found\n");
  client.printf("HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\n"
                "Cache-Control: no-store\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\n\r\n%s",
                route?"200 OK":"404 Not Found",route==1?"application/json":"text/plain",
                unsigned(strlen(body)),body);
  closeClient();
}
static void poll(){
  if(!listening){server.begin();listening=true;}
  if(!active){
    if(!server.hasClient())return;
    client=server.accept();client.setTimeout(100);
    active=true;cr=false;total=used=lines=route=0;expiry=millis()+1500;
  }
  if(due(expiry)||!client.connected()){closeClient();return;}
  for(unsigned budget=512;budget&&client.available();--budget){
    const int c=client.read();
    if(c<0)break;
    if(++total>2048){closeClient();return;}
    if(cr){
      if(c!='\n'){closeClient();return;}
      cr=false;
      if(!lines){
        first[used]=0;
        if(!strcmp(first,"GET /health HTTP/1.1")||!strcmp(first,"GET /health HTTP/1.0"))route=1;
        else if(!strcmp(first,"GET /reset HTTP/1.1")||!strcmp(first,"GET /reset HTTP/1.0"))route=2;
      }else if(!used){respond();return;}
      ++lines;used=0;continue;
    }
    if(c=='\r'){cr=true;continue;}
    if(c<32||(!lines&&used>=sizeof(first)-1)){closeClient();return;}
    if(!lines)first[used]=char(c);
    ++used;
  }
}
} // namespace Health

static void stopNetwork() {
  Health::stop();
  joinWanted=connecting=false;earlyRetry=0;
  link.close();running=false;authenticated=false;
  WiFi.setAutoReconnect(false);wifi_station_disconnect();
  settle=true;offlineAt=millis()+125;
}
static bool joinNetwork() {
  if(!configOK||!cfg.ssid[0]||R8::fault())return false;
  stopNetwork();
  delay(30);
  bool ok=cfg.fixed?WiFi.config(IPAddress(cfg.ip),IPAddress(cfg.gw),IPAddress(cfg.mask),IPAddress(cfg.dns))
                   :WiFi.config(IPAddress(0U),IPAddress(0U),IPAddress(0U));
  if(!ok)return false;
  settle=false;joinWanted=connecting=true;reason=0;joinTries=1;
  nextAttempt=millis()+9000;
  WiFi.begin(cfg.ssid,cfg.pass);
  return true;
}
static void serviceNetwork() {
  if(needsClose){needsClose=false;Health::stop();link.close();running=false;authenticated=false;}
  if(online())Health::poll();else if(Health::listening)Health::stop();
  if(R8::fault())return;
  if(online()) {
    connecting=settle=false;
    if(!running) { link.setNoDelay(true); running=link.begin(); }
    P8::poll();
    return;
  }
  if(connecting && joinTries<3 && (due(nextAttempt)||(earlyRetry&&due(earlyRetry)))){
    // Retry a transient scan/auth refusal without waiting for the full backoff.
    // Remain on the SDK's channel throughout a connection attempt.
    ++joinTries;earlyRetry=0;nextAttempt=millis()+9000;
    wifi_station_disconnect();delay(40);
    WiFi.begin(cfg.ssid,cfg.pass);
    return;
  }
  if(connecting&&due(nextAttempt)){
    wifi_station_disconnect();connecting=false;settle=true;
    offlineAt=millis()+150; nextAttempt=millis()+15000;
  }
  if(settle && !connecting && due(offlineAt)) {
    if(wifi_set_channel(6)&&wifi_get_channel()==6)settle=false;
    else offlineAt=millis()+250;
  }
  // A busy wired viewer must not postpone recovery indefinitely.
  if(!connecting && joinWanted && due(nextAttempt) && (millis()-lastRx>1500||due(nextAttempt+5000)))joinNetwork();
}
static void printNet(Print &p,bool usb) {
  bool up=online();String ssid64=base64::encode((const uint8_t*)cfg.ssid,strlen(cfg.ssid));
  p.printf("NET {\"id\":\"%06x\",\"version\":8,\"online\":%s,\"ssid64\":\"%s\",\"ip\":\"%s\",",
           ESP.getChipId(),yn(up),ssid64.c_str(),up?WiFi.localIP().toString().c_str():"0.0.0.0");
  p.printf("\"dhcp\":%s,\"auto\":%s,\"channel\":%u,\"rssi\":%d,\"fault\":%s,\"heap\":%u,",
           yn(!cfg.fixed),yn(cfg.join),up?wifi_get_channel():0,up?int(WiFi.RSSI()):0,yn(R8::fault()),ESP.getFreeHeap());
  p.printf("\"static\":\"%s\",\"gw\":\"%s\",\"mask\":\"%s\",\"dns\":\"%s\",",
           IPAddress(cfg.ip).toString().c_str(),IPAddress(cfg.gw).toString().c_str(),
           IPAddress(cfg.mask).toString().c_str(),IPAddress(cfg.dns).toString().c_str());
  const char *detail=yn(R8::hasReadback());
  p.printf("\"activeSsid64\":\"%s\",\"openAp\":%s,\"calPpm10\":",up?base64::encode(WiFi.SSID()).c_str():"",yn(cfg.ssid[0]&&!cfg.pass[0]));
  if(validTrim(trim))p.print(trim.ppm10);else p.print("null");
  p.print(",");
  p.printf("\"minor\":5,\"live\":%s,\"mss\":%u,\"rx2\":%s,\"rx3\":%s,\"bank8\":%s,\"zcap\":true,",detail,unsigned(TCP_MSS),detail,detail,detail);
  p.printf("\"spec\":true,\"capPhase\":true,\"gpio\":%s,\"replay\":%s,",yn(usb),yn(usb));
  p.printf("\"tcpProbes\":%u,\"tcpWaitMs\":%u,\"tcpQueued\":%u,\"tcpBusy\":%u,",
           link.probes(),link.maxAckMs(),link.txRetries(),link.busyProbes());
  printCounters(p);
  p.printf(",\"retries\":%u,\"reason\":%u,\"pace\":%u,\"baud\":%u,\"connecting\":%s,\"saved\":%s,\"freeBlock\":%u,\"ready\":%s}\n",retries,
           unsigned(reason),pace,serialSpeed,yn(connecting),yn(configOK),ESP.getMaxFreeBlockSize(),
           yn(availableRF()));
}
static void scan(Print& p) {
  if(connecting||R8::fault()){p.print("ERR busy\n");return;}
  const int n=WiFi.scanNetworks(false,false);
  if(n<0){p.print("ERR scan\n");return;}
  p.print("APS [");
  for(int i=0;i<n && i<24;i++){
    p.printf("%s{\"ssid64\":\"%s\",\"rssi\":%d,\"ch\":%d}",i?",":"",
      base64::encode(WiFi.SSID(i)).c_str(),int(WiFi.RSSI(i)),int(WiFi.channel(i)));
    yield();
  }
  WiFi.scanDelete();p.print("]\n");
  if(!online()){settle=true;offlineAt=millis()+100;}
}
// 0 = disabled, 1 = random, 2..1001 = fixed offset + 2. All per-link
// defaults are cleared on startup, and on WebSocket ownership changes.
struct CapturePhase {
  uint16_t code;
  bool parse(const char *token){
    if(!strcmp(token,"OFF")){code=0;return true;}
    if(!strcmp(token,"RANDOM")){code=1;return true;}
    uint32_t us;
    if(!number(token,us)||us>999)return false;
    code=uint16_t(us+2);return true;
  }
  int choose() const {
    if(!code)return -1;
    return code==1?int(os_random()%1000u):int(code)-2;
  }
  void describe(Print& p) const {
    if(code<2)p.print(code?"CAPPHASE RANDOM\n":"CAPPHASE OFF\n");
    else p.printf("CAPPHASE FIXED %u\n",unsigned(code-2));
  }
};

// D1 mini accessory outputs only. Never expose boot-strap pins, flash, UART,
// the on-board LED or the reset pin. All states are volatile. GPIO numbers
// are chip numbers. Output control is deliberately restricted to local USB.
namespace Accessories {
static constexpr uint8_t pins[]={4,5,12,13,14};
static char level[sizeof(pins)];
static void release(){
  for(unsigned i=0;i<sizeof(pins);++i){
    pinMode(pins[i],INPUT);
    level[i]='Z';
  }
}
static void describe(Print& p){
  p.print("GPIO");
  for(unsigned i=0;i<sizeof(pins);++i)p.printf(" %u:%c",unsigned(pins[i]),level[i]);
  p.print('\n');
}
static void change(Print& p,const char* pin,const char* value){
  unsigned id;
  if(number(pin,id)&&value[0]&&!value[1]&&
     (value[0]=='Z'||value[0]=='0'||value[0]=='1')){
    for(unsigned i=0;i<sizeof(pins);++i)if(id==pins[i]){
      if(value[0]=='Z')pinMode(id,INPUT);
      else{
        // Set the latch before driving a previously high-impedance pin.
        digitalWrite(id,value[0]=='1'?HIGH:LOW);
        if(level[i]=='Z')pinMode(id,OUTPUT);
      }
      level[i]=value[0];
      p.printf("OK GPIO %u %c\n",id,level[i]);
      return;
    }
  }
  p.print("ERR gpio_args\n");
}
} // namespace Accessories

// Per-transport compatibility settings. No state leaks across WS sessions.
struct Legacy {
  CapturePhase phase;
  unsigned mhz,gain;
  unsigned center() const {return mhz?mhz:2437;}
};
static Legacy wired,remote;
static uint16_t rawCount;
static bool rawUsb;
enum class Kind:uint8_t {Rx,Extended,Zoom,Cap20,Scan};
struct Request {
  Kind kind;
  CapturePhase phase;
  bool est,bank8,maximum;
  unsigned count,n,gain;
  uint32_t pll[3],ratio[3],fft,first,bins;
  R8::WindowInfo meta[3];
  bool zoom()const{return kind==Kind::Zoom;}
  bool legacy()const{return kind==Kind::Cap20||kind==Kind::Scan;}
  bool parse(char** words,int argc,const Legacy& config){
    phase=config.phase;
    // One bounded full spectrum. Mean/max applies to FFT blocks inside the
    // same BANK0 burst. The response uses the existing ZDATA1 framing.
    if(!strcmp(words[0],"SPEC")){
      kind=Kind::Zoom;count=1;
      if(argc!=7&&argc!=8)return false;
      if(!number(words[1],n)||n<256||n>2048||(n&(n-1))||
         !number(words[2],gain)||gain>29||!number(words[3],pll[0])||
         pll[0]<2050000||pll[0]>3200000||!number(words[4],ratio[0])||
         (ratio[0]!=1&&ratio[0]!=5)||!number(words[5],fft)||
         fft<256||fft>n||(fft&(fft-1)))return false;
      maximum=!strcmp(words[6],"MAX");
      if(!maximum&&strcmp(words[6],"MEAN"))return false;
      first=0;bins=fft;
      return argc==7||phase.parse(words[7]);
    }
    if(!strcmp(words[0],"ZCAP")){
      kind=Kind::Zoom;count=1;
      if(argc!=5&&argc!=7&&argc!=8)return false;
      if(!number(words[1],n)||(n!=512&&n!=1024&&n!=2048))return false;
      if(argc==5){
        gain=config.gain;pll[0]=config.center()*1000;ratio[0]=1;
        if(!number(words[2],fft)||!number(words[3],first)||!number(words[4],bins))return false;
      }else{
        fft=n;
        if(!number(words[2],gain)||gain>29||!number(words[3],pll[0])||
           pll[0]<2050000||pll[0]>3200000||!number(words[4],ratio[0])||
           (ratio[0]!=1&&ratio[0]!=5)||!number(words[5],first)||!number(words[6],bins)||
           (argc==8&&!number(words[7],fft)))return false;
      }
      return (fft==512||fft==1024||fft==2048)&&fft<=n&&first<fft&&bins&&bins<=fft-first;
    }
    if(!strcmp(words[0],"CAP20")||!strcmp(words[0],"SCAN")){
      kind=!strcmp(words[0],"SCAN")?Kind::Scan:Kind::Cap20;
      count=kind==Kind::Scan?3:1;gain=config.gain;
      if(argc!=int(2+count)||!number(words[1],n)||n<2||n>2048)return false;
      if(count==1){
        pll[0]=config.center()*1000;ratio[0]=1;
        return !strcmp(words[2],"1");
      }
      unsigned prev=0;
      for(unsigned i=0;i<3;i++){
        uint32_t f;
        if(!number(words[2+i],f)||f<2412||f>2462||f<=prev)return false;
        pll[i]=f*1000;ratio[i]=1;prev=f;
      }
      return true;
    }
    // RX3 appends precision and phase to the RX2 arguments. Neither
    // override persists. Its response stays byte-compatible with DATA2.
    const bool extended=!strcmp(words[0],"RX3");
    kind=extended||!strcmp(words[0],"RX2")?Kind::Extended:Kind::Rx;
    if(kind==Kind::Extended&&!R8::hasReadback())return false;
    if(extended){
      if(argc!=8&&argc!=12)return false;
      argc-=2;
      if(!phase.parse(words[argc+1]))return false;
      const bool eight=!strcmp(words[argc],"8");
      if(!eight&&(strcmp(words[argc],"10")||!strcmp(words[1],"E")))return false;
      bank8=eight&&!strcmp(words[1],"B");
    }
    if(argc!=6 && argc!=10)return false;
    count=(argc-4)/2;
    est=!strcmp(words[1],"E");
    if(!est && strcmp(words[1],"B"))return false;
    uint32_t length,g;
    if(!number(words[2],length)||length<256||length>2048||(length&(length-1))||
       !number(words[3],g)||g>29)return false;
    n=length;gain=g;
    uint32_t prev=0;
    for(unsigned i=0;i<count;i++){
      if(!number(words[4+i*2],pll[i])||pll[i]<2050000||pll[i]>3200000||
         !number(words[5+i*2],ratio[i])||(ratio[i]!=1&&ratio[i]!=5))return false;
      uint32_t sixRF=pll[i]*(ratio[i]==5?5u:6u);
      if(sixRF<=prev)return false;
      prev=sixRF;
    }
    return true;
  }
};
// Control responses, including NET? and AP?, can be longer than a CH340
// USB packet. Use the same pacing as the I/Q path across printf boundaries.
static void usbGap() {
  if(!pace)return;
  Serial.flush();
  if(pace>=1000)delay(pace/1000);
  if(pace%1000)delayMicroseconds(pace%1000);
}
struct SerialReply final : Print {
  size_t used=0;
  size_t write(uint8_t c) override {return write(&c,1);}
  size_t write(const uint8_t *buf,size_t n) override {
    if(!pace)return Serial.write(buf,n);
    size_t done=0;
    while(done<n){
      if(used==64){usbGap();used=0;}
      const size_t chunk=std::min(n-done,64-used);
      const size_t sent=Serial.write(buf+done,chunk);
      used+=sent;done+=sent;
      if(sent!=chunk)break;
    }
    return done;
  }
};
static bool payload(Print& p,bool usb,const uint8_t *data,size_t size){
  if(!usb)return link.write(data,size)==size;
  usbGap();
  for(size_t pos=0;pos<size;) {
    size_t take=std::min(size-pos, size_t(pace?64:512));
    if(Serial.write(data+pos,take)!=take)return false;
    pos+=take;
    usbGap();
    yield();
  }
  return true;
}
static bool guardOK(const uint8_t *data,size_t bytes){
  for(int i=0;i<16;i++)if(data[i-16]!=0x8d||data[bytes+i]!=0xd8)return false;
  return true;
}
// Keep the original allocation briefly, only for a USB data frame. A lost
// CH340 byte can then be repaired without taking a different RF snapshot.
// The next USB command, RF acquisition or timeout releases it.
struct LastPayload {
  uint8_t *allocation;
  const uint8_t *data;
  unsigned bytes,id,crc,expires;
  void clear(){
    if(allocation)free(allocation);
    allocation=nullptr;data=nullptr;bytes=0;
  }
  void expire(){if(allocation&&due(expires))clear();}
  void resend(Print& p,const char *token){
    unsigned requested;
    expire();
    if(!allocation||!number(token,requested)||requested!=id){
      p.print("ERR expired\n");return;
    }
    p.printf("REPLAY %u %u %08x\n",id,bytes,crc);
    if(!payload(p,true,data,bytes))++metrics.sendErrors;
    clear();
  }
};
static LastPayload replay;
static bool sendCapture(Print& p,bool usb,const Request& req,uint8_t *data,size_t bytes,uint32_t us,uint8_t *imag) {
  const uint32_t id=++sequence;
  const unsigned size=bytes*req.count;
  const auto &w=req.meta[0];
  if(req.zoom()){
    const uint32_t start=micros();
    uint16_t clips=0;
    uint8_t *z=zoomSpectrum(req.n,req.fft,req.first,req.bins,data,reinterpret_cast<int32_t*>(imag+16),clips,req.maximum);
    if(!R8::intact(req.n)||!guardOK(data,bytes)||!guardOK(imag+16,req.fft*sizeof(int32_t))){
      ++metrics.guardErrors;
      p.print("ERR guard\n");return false;
    }
    const uint32_t crc=FastCrc32::digest(z,req.bins),elapsed=micros()-start;
    p.printf("ZDATA1 %u %u %u %u %u %08x %u %u %u\n",req.n,req.fft,req.first,req.bins,
             id,crc,(w.captureCycles+159)/160,elapsed,unsigned(clips));
    if(usb&&!pushing)replay={data-16,z,req.bins,id,crc,0};
    return payload(p,usb,z,req.bins);
  }
  if(req.kind==Kind::Scan){
    p.printf("SWEEP3 %u %u %u %u %u\n",id,req.n,req.pll[0]/1000,req.pll[1]/1000,req.pll[2]/1000);
    for(unsigned i=0;i<3;i++){
      const auto& m=req.meta[i];
      p.printf("WINDOW %u %u %u %08x %u %u\n",i,req.pll[i]/1000,req.n,m.crc,
               (m.captureCycles+159)/160,(m.borrowCycles+159)/160);
      if(!payload(p,usb,data+bytes*i,bytes))return false;
    }
    return true;
  }
  if(req.kind==Kind::Cap20){
    p.printf("DATA %u %08x %u\n",req.n,w.crc,(w.captureCycles+159)/160);
  }else{
    const uint32_t crc=FastCrc32::digest(data,size);
    if(req.kind==Kind::Rx)p.printf("DATA %u %u %08x %u\n",id,size,crc,us);
    else{
      p.printf("DATA2 %u %u %08x %u %u",id,size,crc,us,req.count);
      if(usb&&!pushing)replay={data-16,data,size,id,crc,0};
      for(unsigned i=0;i<req.count;i++){
        const auto &m=req.meta[i];
        p.printf(" %u %u %u %u %08x",m.pllKHz,m.ratio,m.captureCycles,m.borrowCycles,m.crc);
      }
      p.write('\n');
    }
  }
  return payload(p,usb,data,size);
}
// RAW? only exposes the unmodified BANK0 data of this client's own last
// successful CAP20, guarded by the original post-capture hash.
static void rawPacket(Print& p,bool usb){
  if(rawUsb!=usb||!rawCount||!R8::intact(rawCount)){p.print("ERR no valid capture\n");return;}
  const size_t bytes=4u*rawCount;
  uint32_t *data=ESP.getFreeHeap()>bytes+4608?static_cast<uint32_t*>(malloc(bytes)):nullptr;
  if(!data){p.print("ERR memory\n");return;}
  for(unsigned i=0;i<rawCount;i++)data[i]=iqStorage.words[i];
  const uint8_t *src=reinterpret_cast<uint8_t*>(data);
  const unsigned crc=FastCrc32::digest(src,bytes);
  if(crc!=R8::lastResult().hash)p.print("ERR guard\n");
  else{
    p.printf("BIN %u %08x\n",unsigned(rawCount),crc);
    if(!payload(p,usb,src,bytes)){++metrics.sendErrors;if(!usb)link.dropClient();}
  }
  free(data);
}

static void receive(Print& p,bool usb,char** args,int argc,const Request* preset=nullptr) {
  ++metrics.requests;
  rawCount=0;
  Request req={};
  auto refused=[&](const char* error){
    ++metrics.failures;
    if(req.count==3)++metrics.sweepFailures;
    if(strstr(error,"busy"))++metrics.busy;
    if(!strcmp(error,"memory"))++metrics.allocationErrors;
    p.printf("ERR %s\n",error);
  };
  if(preset)req=*preset;
  else if(!req.parse(args,argc,usb?wired:remote)){refused("arguments");return;}
  if(R8::fault()){refused("radio_fault");return;}
  lastRx=millis();
  const bool up=online();
  if(up&&(wifi_get_channel()<1||wifi_get_channel()>11)){refused("AP_channel_1_11");return;}
  if((!up&&(!usb||connecting||settle))||(up&&!P8::ready())){refused("busy");return;}
  const size_t bytes=req.zoom()?zoomSpace(req.n,req.fft,req.bins):
                     (req.est||req.bank8)?req.n*2:(req.n*5+1)/2;
  const size_t total=bytes*req.count;
  const size_t imBytes=req.zoom()?req.fft*sizeof(int32_t):0;
  if(ESP.getFreeHeap()<total+imBytes+(req.zoom()?8224:4608)){refused("memory");return;}
  uint8_t* buffer=static_cast<uint8_t*>(malloc(total+32));
  if(!buffer){refused("memory");return;}
  uint8_t* imag=nullptr;
  if(imBytes){
    imag=static_cast<uint8_t*>(malloc(imBytes+32));
    if(!imag){free(buffer);refused("memory");return;}
    memset(imag,0x8d,16);memset(imag+imBytes+16,0xd8,16);
  }
  memset(buffer,0x8d,16);memset(buffer+total+16,0xd8,16);
  if(usb)Serial.flush();
  uint32_t t=micros();
  bool ok=false,awake=false;
  const char *err=nullptr;
  unsigned failed=0;
  // Draw independent offsets before borrowing the radio. A clean retry
  // uses the same target offsets, without calling SDK RNG under IRQ mask.
  int phases[3];
  for(unsigned i=0;i<req.count;++i)phases[i]=req.phase.choose();
  // Repeat only a clean refusal, never a damaged or partly sent transaction.
  for(unsigned attempt=0;attempt<4;attempt++) {
    if(up && !P8::sleepForCapture()){
      free(imag);free(buffer);refused(P8::error());return;
    }
    ok=R8::begin(up);
    failed=0;
    for(unsigned i=0;ok&&i<req.count;i++){
      uint8_t* dest=buffer+16+i*bytes;
      ok=R8::window(req.pll[i],req.ratio[i]==5,req.gain,req.est,req.n,dest,req.legacy(),req.zoom(),req.bank8,phases[i]);
      if(!ok){failed=i+1;break;}
      if(req.kind!=Kind::Rx){
        req.meta[i]=R8::lastWindow();
        if(!req.zoom())req.meta[i].crc=FastCrc32::digest(dest,bytes);
      }
    }
    err=ok?nullptr:R8::error();
    const bool complete=R8::end();
    if(!complete){ok=false;err=R8::error();}
    awake=!R8::fault() && (!up||P8::resume());
    if(ok || !complete || !awake || !err || attempt==3 ||
       !(strstr(err,"busy") || !strcmp(err,"rx_session_gate_acquire_failed") ||
         !strcmp(err,"rx_gate_not_idle") || !strcmp(err,"home_pll_not_stable")))break;
    ++retries;delay(2u<<attempt);
    if(online()!=up || (!usb && (!link.connected()||link.epoch()!=wsEpoch)))break;
  }
  const uint32_t us=micros()-t;
  metrics.lastUs=us;
  bool intact=guardOK(buffer+16,total);
  if(ok&&!req.zoom()&&req.kind!=Kind::Rx){
    for(unsigned i=0;i<req.count;i++)
      intact&=req.meta[i].crc==FastCrc32::digest(buffer+16+i*bytes,bytes);
  }
  bool sent=false;
  if(R8::fault()){
    if(usb)p.print("ERR restore\n");else link.dropClient();
  }else if(!awake)p.print("ERR recovering\n");
  else if(!intact){++metrics.guardErrors;p.print("ERR guard\n");}
  else if(!ok){
    if(err&&strstr(err,"busy"))++metrics.busy;
    p.printf("ERR %s %u\n",err?err:"radio",failed);
  }else if(!usb&&(!link.connected()||link.epoch()!=wsEpoch)){
    ++metrics.sendErrors;
  }else{
    const unsigned guards=metrics.guardErrors;
    sent=sendCapture(p,usb,req,buffer+16,bytes,us,imag);
    if(!sent&&guards==metrics.guardErrors){++metrics.sendErrors;if(!usb)link.dropClient();}
  }
  if(sent){
    ++metrics.captures;metrics.windows+=req.count;
    lastPll=req.meta[req.count-1].pllKHz;lastRatio=req.meta[req.count-1].ratio;lastGain=req.gain;
    if(req.zoom())++metrics.previews;
    if(req.kind==Kind::Cap20){rawCount=req.n;rawUsb=usb;}
    if(req.count==3){
      ++metrics.sweeps;metrics.lastSweep=sequence;
      metrics.lastBytes=total;metrics.lastSweepUs=us;
    }
  }else{
    ++metrics.failures;
    if(req.count==3)++metrics.sweepFailures;
  }
  free(imag);
  if(replay.allocation==buffer){
    if(sent)replay.expires=millis()+2200;
    else replay.clear();
  }else free(buffer);
  lastRx=millis();
}
// A single leased producer. Every frame has a generation prefix so a
// receiver can discard an incomplete USB block without waiting for SYNC.
struct LiveSession {
  Request plan;
  uint32_t tag,interval,next,expiry,epoch,statusAt;
  bool usb;
  void end(Print& p){
    p.printf("\n@%u END\n",tag);tag=0;
  }
  void push(Print& p){
    const uint32_t start=micros(),before=metrics.captures;
    p.printf("\n@%u ",tag);
    pushing=true;
    receive(p,usb,nullptr,0,&plan);
    pushing=false;
    if(!usb&&!link.endPacket()){link.dropClient();tag=0;return;}
    // No catch-up queue and no replay. Back off on an unavailable radio.
    next=metrics.captures==before?micros()+45000u:start+interval;
  }
  void poll(){
    if(!tag)return;
    if(!usb&&(!running||!authenticated||!link.connected()||link.epoch()!=epoch)){tag=0;return;}
    if(due(expiry)){
      if(usb){SerialReply reply;end(reply);}
      else{end(link);if(!link.endPacket())link.dropClient();}
      return;
    }
    if(int32_t(micros()-next)<0)return;
    if(usb){
      if(Serial.available())return;
      SerialReply reply;push(reply);
    }else{
      if(link.available()||!link.canStartFrame())return;
      push(link);
    }
  }
};
static LiveSession live;
static void dispatch(Print& p,bool usb,char* line) {
  char *args[15],*state=nullptr;
  int count=0;
  for(char* s=strtok_r(line," ",&state);s;s=strtok_r(nullptr," ",&state)){
    if(count==15){p.print("ERR arguments\n");return;}
    args[count++]=s;
  }
  if(!count)return;
  auto cmd=[&](const char* verb,int n){return count==n&&!strcmp(args[0],verb);};
  if(!usb&&!authenticated){
    if(cmd("AUTH",2)&&validKey(args[1])){authenticated=true;p.print("OK AUTH\n");}
    else {++metrics.authFailures;p.print("ERR auth\n");link.endPacket();link.dropClient();}
    return;
  }
  uint32_t token=0;
  if(cmd("TICK",2)||cmd("STOP",2)){
    if(!number(args[1],token)||!token)return;
    if(cmd("STOP",2)){
      if(live.tag==token&&live.usb==usb)live.tag=0;
      p.printf("\n@%u END\n",token);
    }else if(live.tag==token&&live.usb==usb){
      live.expiry=millis()+3200;
      // Status shares the same ordered stream. No stop / restart every 5 s.
      if(due(live.statusAt)){
        live.statusAt=millis()+5000;
        p.printf("\n@%u ",token);printNet(p,usb);
      }
    }
    return;
  }
  if(!strcmp(args[0],"LIVE")){
    uint32_t interval;
    Request req={};
    if(count<10||!number(args[1],token)||!token||!number(args[2],interval)||interval>1000000||
       (strcmp(args[3],"RX3")&&strcmp(args[3],"SPEC")&&strcmp(args[3],"ZCAP"))||
       !req.parse(args+3,count-3,usb?wired:remote)){
      p.printf("\n@%u ERR arguments\n",token);return;
    }
    if(live.tag&&live.usb!=usb){p.printf("\n@%u ERR busy\n",token);return;}
    replay.clear();
    live={req,token,interval,micros(),millis()+3200,link.epoch(),millis()+5000,usb};
    return;
  }
  if(live.tag&&live.usb==usb)live.tag=0;
  if(usb&&cmd("REPLAY",2)){replay.resend(p,args[1]);return;}
  if(usb)replay.clear();
  if(cmd("SYNC",1)){p.print("OK SYNC\n");return;}
  if(cmd("SYNC",2)){p.printf("SYNC %s\n",args[1]);return;}
  if(cmd("NET?",1)){printNet(p,usb);return;}
  if(cmd("BOARD?",1)){p.printf("BOARD ESP8266EX WEBSDR 8.5 %u\n",serialSpeed);return;}
  if(cmd("CAPS",1)){
    p.printf("CAPS V8 B40000000 E1600000 IQ10 IQ8 SWEEP3 CRC32 PLL_KHZ MAX2048%s ZOOMFFT RXLIMITS GAIN TUNEEXT WEBSOCKET NETINFO PERF CAPPHASE SPEC%s\n",
      R8::hasReadback()?" RX2 RX3 BANK8 LIVE":"",usb?" GPIO":"");return;
  }
  // Phase defaults are per transport. Legacy frequency and gain apply only
  // to CAP20, SCAN and short-form ZCAP.
  // No persistent configuration or RF register is changed here.
  Legacy& profile=usb?wired:remote;
  if(cmd("CAPPHASE?",1)){profile.phase.describe(p);return;}
  if(!strcmp(args[0],"CAPPHASE")){
    CapturePhase next={};
    const bool valid=(count==2&&next.parse(args[1])&&next.code<2)||
      (count==3&&!strcmp(args[1],"FIXED")&&next.parse(args[2])&&next.code>=2);
    if(!valid){p.print("ERR arguments\n");return;}
    profile.phase=next;
    p.print("OK ");profile.phase.describe(p);return;
  }
  uint32_t value;
  if(cmd("INFO",1)){p.print("ESP8266SDR 6 burst 2048\n");return;}
  if(cmd("LIMITS?",1)){p.print("LIMITS {\"gain\":[0,29,1],\"bandwidth\":null,\"rates\":[40000000],\"bits\":[10]}\n");return;}
  if(cmd("TRANSPORT?",1)){
    if(usb)p.printf("TRANSPORT USB %u\n",serialSpeed);else p.print("TRANSPORT WEBSOCKET 81\n");
    return;
  }
  if(cmd("RANGE?",1)){p.print("RANGE 2412 2462 1\n");return;}
  if(cmd("GAIN?",1)){p.printf("GAIN MANUAL %u 0 29\n",profile.gain);return;}
  if(cmd("GAIN",3)&&!strcmp(args[1],"MANUAL")){
    if(!number(args[2],value)||value>29){p.print("ERR gain\n");return;}
    profile.gain=value;p.printf("OK GAIN MANUAL %u\n",value);return;
  }
  if(cmd("FREQ",2)){
    if(!number(args[1],value)||value<2412||value>2462){p.print("ERR frequency\n");return;}
    profile.mhz=value;p.printf("OK FREQ %u\n",value);return;
  }
  if(cmd("STAT?",1)){
    const auto &r=R8::lastResult();
    p.printf("STAT {\"seq\":%u,\"n\":%u,\"valid\":%s,\"code\":%u,\"ready\":%s,\"guards\":%u,\"beyond\":%u,",
      r.sequence,r.requested,yn(r.valid),unsigned(r.code),yn(availableRF()),r.guards,r.beyond);
    p.printf("\"changed\":%u,\"cycles\":%u,\"low\":%u,\"status\":%u,\"baud\":%u,\"paceUs\":%u,",
      r.changed,r.cycles,unsigned(r.sawLow),r.status,serialSpeed,pace);
    p.printf("\"phaseTargetUs\":%d,\"phaseWaitCycles\":%u,",R8::phaseTargetUs(),R8::phaseWaitCycles());
    p.printf("\"lastPllKHz\":%u,\"lastRatio\":%u,\"lastGain\":%u,",lastPll,lastRatio,lastGain);
    p.printf("\"heap\":%u,\"freq\":%u,\"gain\":%u,\"data\":\"0x%08x\",\"fault\":%s}\n",
      ESP.getFreeHeap(),profile.center(),profile.gain,unsigned(uintptr_t(&iqStorage)),yn(R8::fault()));return;
  }
  if(cmd("PERF?",1)){
    p.printf("PERF {\"retries\":%u,",retries);printCounters(p);p.print("}\n");return;
  }
  if(cmd("SWEEP?",1)){
    p.printf("SWEEP {\"completed\":%u,\"failed\":%u,\"lastId\":%u,\"lastWindows\":%u,\"lastBytes\":%u,\"sweepDurationUs\":%u}\n",
      metrics.sweeps,metrics.sweepFailures,metrics.lastSweep,metrics.sweeps?3:0,metrics.lastBytes,metrics.lastSweepUs);return;
  }
  if(cmd("RAW?",1)){if(live.tag)p.print("ERR busy\n");else rawPacket(p,usb);return;}
  if(!strcmp(args[0],"RX")||!strcmp(args[0],"RX2")||!strcmp(args[0],"ZCAP")||
     !strcmp(args[0],"RX3")||!strcmp(args[0],"SPEC")||
     !strcmp(args[0],"CAP20")||!strcmp(args[0],"SCAN")){
    if(live.tag){p.print("ERR busy\n");return;}
    if(!usb)replay.clear();
    receive(p,usb,args,count);return;
  }
  if(!usb){p.print("ERR usb_only\n");return;}
  if(cmd("GPIO?",1)){Accessories::describe(p);return;}
  if(cmd("GPIO",3)){Accessories::change(p,args[1],args[2]);return;}
  if(cmd("KEY?",1)){
    if(!configOK){p.print("ERR storage\n");return;}
    char key[33];getKey(key);p.printf("KEY %s\n",key);
  }else if(cmd("TRIM",2)){
    Trim t={};
    if(strcmp(args[1],"CLEAR")){
      const bool neg=args[1][0]=='-';
      if(!number(args[1]+(neg?1:0),value)||value>1500){p.print("ERR trim\n");return;}
      t.magic=0x38504c4c;t.ppm10=neg?-int32_t(value):int32_t(value);
      t.crc=FastCrc32::digest(&t,offsetof(Trim,crc));
    }
    Config same=cfg;
    if(!configOK||(memcmp(&trim,&t,sizeof(t))&&!save(same,t))){p.print("ERR storage\n");return;}
    p.print("OK TRIM\n");
  }else if(cmd("AP?",1)){
    if(live.tag)p.print("ERR busy\n");else scan(p);
  }
  else if(!strcmp(args[0],"SET")){
    Config next;
    if(!configOK || !parseConfig(args,count,next)){p.print("ERR config\n");return;}
    if(!save(next)){p.print("ERR storage\n");return;}
    p.print("OK SET\n");
  }else if(cmd("WIFI",2)){
    if(!strcmp(args[1],"OFF"))stopNetwork();
    else if(strcmp(args[1],"ON")||!joinNetwork()){p.print("ERR wifi_config\n");return;}
    p.print("OK WIFI\n");
  }else if(cmd("FORGET",1)||cmd("FACTORY",1)) {
    bool factory=cmd("FACTORY",1);stopNetwork();
    if(!configOK||!resetSettings(factory)){p.print("ERR storage\n");return;}
    p.printf("OK %s\n",args[0]);
    if(factory){Accessories::release();Serial.flush();delay(45);ESP.restart();}
  }else if(cmd("REBOOT",1)) {
    Accessories::release();p.print("OK REBOOT\n");Serial.flush();delay(45);ESP.restart();
  }else if(cmd("PACE",2)&&number(args[1],value)&&value<=5000){
    pace=value;p.print("OK PACE\n");
  }else if(cmd("BAUD",2)&&number(args[1],value)&&value==serialSpeed){
    p.print("OK BAUD\n");
  }else p.print("ERR command\n");
}
struct Parser {
  char line[320];
  uint16_t used;
  bool bad;
  void clear(){memset(line,0,sizeof(line));used=0;bad=false;}
  template<class T> void step(T& io,bool usb) {
    for(int i=0;i<384&&io.available();i++){
      int c=io.read();
      if(c<0)break;
      if(c=='\n'){
        if(bad)io.print("ERR line\n");
        else {
          line[used]=0;
          if(usb){SerialReply reply;dispatch(reply,true,line);}
          else dispatch(io,false,line);
        }
        clear();
        if(!usb&&!link.endPacket())link.dropClient();
        return;
      }
      if(c=='\r')continue;
      if(c<32||c>126||used>=sizeof(line)-1)bad=true;
      else line[used++]=char(c);
    }
  }
};
static Parser uart,ws;
static void start(){
  Accessories::release();
  metrics.boot=os_random();
  pace=1500;  // CH340 inter-block guard, UART clock stays at 1,500,000.
  Serial.begin(serialSpeed);Serial.setDebugOutput(false);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);WiFi.setAutoConnect(false);WiFi.setAutoReconnect(false);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  joined=WiFi.onStationModeConnected([](const WiFiEventStationModeConnected& e){++metrics.joins;P8::connected(e.bssid);});
  left=WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected& e){
    ++metrics.disconnects;P8::disconnected();needsClose=true;reason=uint8_t(e.reason);
    if(!connecting){settle=true;offlineAt=millis()+200;nextAttempt=millis()+4000;}
    else if(reason>=200 && !earlyRetry)earlyRetry=millis()+550;
  });
  gotIP=WiFi.onStationModeGotIP([](const WiFiEventStationModeGotIP&){reason=0;earlyRetry=0;connecting=settle=false;});
  stopNetwork();delay(150);loadSettings();
  if(cfg.join&&cfg.ssid[0])joinNetwork();
  Serial.print("READY V8\n");
}
static void poll(){
  replay.expire();
  serviceNetwork();
  uart.step(Serial,true);
  if(running){
    link.poll();
    if(link.epoch()!=wsEpoch){wsEpoch=link.epoch();remote={};if(!rawUsb)rawCount=0;ws.clear();authenticated=false;authDeadline=millis()+5000;}
    if(link.connected()){
      if(!authenticated&&due(authDeadline))link.dropClient();
      else ws.step(link,false);
    }
  }
  link.liveMode(live.tag&&!live.usb);
  live.poll();
  yield();
}
} // V8
