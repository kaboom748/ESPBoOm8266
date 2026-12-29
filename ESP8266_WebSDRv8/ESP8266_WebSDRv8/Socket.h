#pragma once
// Adapted from ESP8266_WebSDR_V4, retained under LGPL-2.1-or-later.
// ===== NetworkWebSocketLink.h =====
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <lwip/tcp.h>
#include <lwip/priv/tcp_priv.h>
#include <include/ClientContext.h>

// Standalone ESP8266 core-only WebSocket byte-stream transport.
// Handshake/frame-header algorithms adapted from Links2004/arduinoWebSockets
// 2.7.2, Copyright (c) 2015 Markus Sattler, LGPL-2.1-or-later.
// The incremental parser and bounded single-client transport are adaptations.
// This file is free software under LGPL version 2.1 or any later version.
// It is supplied without warranty; see the accompanying COPYING.LESSER.
// Upstream: https://github.com/Links2004/arduinoWebSockets
// Framing: https://www.rfc-editor.org/rfc/rfc6455
class NetworkWebSocketLink : public Print {
 public:
  using Print::write;
  static constexpr uint32_t OutputTimeoutMs = 5000;
  // Include the largest WebSocket header inside one 1460-byte TCP segment.
  // Four bytes are reserved before the payload, in the existing TX RAM budget.
  #ifndef WEBSDR_TX_BYTES
  #define WEBSDR_TX_BYTES 1460
  #endif
  static constexpr size_t TxPrefix = 4, TxCapacity = WEBSDR_TX_BYTES-TxPrefix, RxCapacity = 1024;
  static_assert(WEBSDR_TX_BYTES >= 128 && WEBSDR_TX_BYTES <= 65535, "Invalid TX byte budget");
  struct Stats {
    uint32_t rxBytes=0, txBytes=0, rxOverflow=0, txErrors=0;
    uint32_t disconnects=0, connects=0, rejectedClients=0, framesTx=0, polls=0;
    uint32_t drainTimeouts=0, writeTimeouts=0, rxHighWater=0, lastDrainAck=0;
    uint32_t acceptedBytes=0, wireTxBytes=0, droppedTxBytes=0, endPackets=0;
    uint32_t protocolErrors=0, handshakeErrors=0, pings=0, pongs=0, peerCloses=0;
  };

  explicit NetworkWebSocketLink(uint16_t port=81);
  bool begin();
  void close();
  void dropClient();  // Discard one damaged transaction; keep the listener.
  void poll();
  bool connected() const;
  uint32_t epoch() const { return _epoch; }
  int available() const { return int(_rxReady); }
  int read();
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t *data, size_t length) override;
  void flush();  // Cooperative service; no frame/ACK wait per serializer chunk.
  bool endPacket(uint32_t timeoutMs=OutputTimeoutMs);
  bool drain(uint32_t timeoutMs=OutputTimeoutMs);  // Additionally wait once for native TCP ACK.
  void setNoDelay(bool enabled=true);
  const Stats &stats() const { return _stats; }
  size_t pendingTx() const { return _txUsed; }
  bool canStartFrame(){
    // Leave the radio on the AP channel while a full send window is outstanding.
    pollAck();
    return connected()&&_client.availableForWrite()>=int(TCP_MSS);
  }
  void liveMode(bool on){if(!on||!_live)_tracking=false;_live=on;}
  uint32_t probes()const{return _probes;}
  uint32_t maxAckMs()const{return _maxAck;}
  uint32_t txRetries()const{return _outputRetries;}
  uint32_t busyProbes()const{return _busyProbes;}

 private:
  static constexpr uint32_t InputTimeoutMs = 3000;
  static constexpr size_t HeaderLineCapacity = 256, HttpLimit = 2048;
  static bool token(const char *value, const char *wanted);
  static bool validKey(const char *key);
  static bool utf8Byte(uint8_t value, uint8_t &need, uint8_t &low, uint8_t &high);
  static bool validClose(const uint8_t *data, size_t length);
  static size_t frameHeader(uint8_t *header, uint8_t opcode, size_t length);
  static bool acceptKey(const char *key, char output[29]);
  bool wireWrite(WiFiClient &client, const uint8_t *data, size_t length,
                 uint32_t started, uint32_t timeoutMs);
  bool sendFrame(uint8_t opcode, const uint8_t *data, size_t length,
                 uint32_t timeoutMs);
  bool sendPending(uint32_t timeoutMs);
  void failPacket();
  void disconnectClient();
  void resetInput();
  void resetHandshake();
  void rejectCandidate();
  void pollHandshake();
  bool handshakeLine();
  bool finishHandshake();
  void pollFrames();
  bool decodeFrameHeader();
  bool finishFrame();
  void protocolError(uint16_t closeCode=1002);

  WiFiServer _server;
  // ESP8266 Arduino 3.1.2 exposes the TCP connection through ClientContext.
  // Never cache its PCB across cooperative yields or touch the server PCB.
  struct StreamClient : WiFiClient {
    using WiFiClient::operator=;
    tcp_pcb *pcb(){return _client?_client->getPCB():nullptr;}
  };
  mutable StreamClient _client;
  bool _live=false,_tracking=false;
  uint32_t _lastAck=0,_idleSince=0,_probes=0;
  uint32_t _maxAck=0,_outputRetries=0,_busyProbes=0,_nextProbe=0;
  uint8_t _attempts=0,_localAttempts=0;
  void pollAck();
  WiFiClient _candidate;
  Stats _stats;
  uint8_t _rx[RxCapacity], _tx[TxPrefix+TxCapacity], _header[14], _control[125];
  char _httpLine[HeaderLineCapacity], _key[25];
  size_t _rxHead=0, _rxSize=0, _rxReady=0, _txUsed=0;
  size_t _httpUsed=0, _httpTotal=0;
  uint32_t _epoch=0, _packetEpoch=0, _candidateSince=0;
  uint32_t _frameSince=0, _fragmentSince=0;
  uint32_t _frameLength=0, _frameRead=0, _messageLength=0;
  uint8_t _headerUsed=0, _headerNeeded=2, _opcode=0, _fragmentOpcode=0;
  uint8_t _mask[4], _utf8Need=0, _utf8Low=0x80, _utf8High=0xBF;
  uint16_t _httpLines=0;
  bool _started=false, _connected=false, _insidePoll=false, _noDelay=true;
  bool _packetOpen=false, _packetError=false, _lastPacketOK=true;
  bool _candidateActive=false, _httpCR=false, _httpRequest=false;
  bool _httpHost=false, _httpUpgrade=false, _httpConnection=false;
  bool _httpVersion=false, _httpKey=false, _frameReady=false, _fin=false;
};


// ===== NetworkWebSocketLink.cpp =====

#include <Hash.h>
#include <base64.h>
#include <ctype.h>
#include <string.h>

NetworkWebSocketLink::NetworkWebSocketLink(uint16_t port) : _server(port) {}

bool NetworkWebSocketLink::begin() {
  if (_started) return true;
  _server.begin();
  _server.setNoDelay(_noDelay);
  _started = true;
  return true;
}

void NetworkWebSocketLink::close() {
  rejectCandidate();
  disconnectClient();
  if (_started) _server.close();
  _started = false;
}

void NetworkWebSocketLink::dropClient() {
  rejectCandidate();
  disconnectClient();
}

bool NetworkWebSocketLink::connected() const {
  return _connected && _client.connected();
}

void NetworkWebSocketLink::setNoDelay(bool enabled) {
  _noDelay = enabled;
  _server.setNoDelay(enabled);
  if (connected()) { _client.setSync(false); _client.setNoDelay(enabled); }
}

void NetworkWebSocketLink::resetInput() {
  _rxHead = _rxSize = _rxReady = 0;
  _headerUsed = 0; _headerNeeded = 2; _frameReady = false;
  _frameLength = _frameRead = _messageLength = 0;
  _fragmentOpcode = _utf8Need = 0;
  _utf8Low = 0x80; _utf8High = 0xBF;
}

void NetworkWebSocketLink::disconnectClient() {
  liveMode(false);
  if (_connected) ++_stats.disconnects;
  _connected = false;
  _client.abort();
  resetInput();
  if (_packetOpen) { _packetError = true; _lastPacketOK = false; }
  if (_txUsed) {
    _stats.droppedTxBytes += _txUsed; _txUsed = 0; ++_stats.txErrors;
  }
}

void NetworkWebSocketLink::resetHandshake() {
  _httpUsed = _httpTotal = _httpLines = 0;
  _httpCR = _httpRequest = _httpHost = _httpUpgrade = false;
  _httpConnection = _httpVersion = _httpKey = false;
  _key[0] = 0;
}

void NetworkWebSocketLink::rejectCandidate() {
  if (_candidateActive) _candidate.abort();
  _candidateActive = false;
  resetHandshake();
}

bool NetworkWebSocketLink::token(const char *value, const char *wanted) {
  const size_t wantedLength = strlen(wanted);
  while (*value) {
    while (*value == ' ' || *value == '\t' || *value == ',') ++value;
    const char *end = value;
    while (*end && *end != ',') ++end;
    const char *trim = end;
    while (trim > value && (trim[-1] == ' ' || trim[-1] == '\t')) --trim;
    if (size_t(trim-value) == wantedLength && !strncasecmp(value, wanted, wantedLength)) return true;
    value = end;
  }
  return false;
}

bool NetworkWebSocketLink::validKey(const char *key) {
  if (strlen(key) != 24 || key[22] != '=' || key[23] != '=') return false;
  int last = 0;
  for (unsigned i = 0; i < 22; ++i) {
    const unsigned char c = key[i];
    if (c >= 'A' && c <= 'Z') last = c-'A';
    else if (c >= 'a' && c <= 'z') last = c-'a'+26;
    else if (c >= '0' && c <= '9') last = c-'0'+52;
    else if (c == '+') last = 62;
    else if (c == '/') last = 63;
    else return false;
  }
  return (last & 15) == 0;  // Canonical base64 of a 16-byte nonce.
}

// The upstream SHA1(key + GUID) -> base64 algorithm; the primitives below
// are supplied by the installed ESP8266 core, with no added library.
bool NetworkWebSocketLink::acceptKey(const char *key, char output[29]) {
  char material[61];
  if (strlen(key) != 24) return false;
  memcpy(material, key, 24);
  memcpy(material+24, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", 37);
  uint8_t digest[20];
  sha1(reinterpret_cast<const uint8_t *>(material), 60, digest);
  const String encoded = base64::encode(digest, sizeof(digest), false);
  if (encoded.length() != 28) return false;
  memcpy(output, encoded.c_str(), 29);
  return true;
}

// The stock two-MSS buffer can stall for an entire RTO on a lost ACK.
// In LIVE only, ask lwIP to probe with its oldest outstanding segment after
// sustained lack of ACK progress. Never write the application payload twice.
// The TCP stack owns sequence numbers, retransmission and congestion state.
void NetworkWebSocketLink::pollAck(){
  if(!_live||!_connected)return;
  tcp_pcb *p=_client.pcb();
  if(!p||p->state!=ESTABLISHED||(!p->unacked&&!p->unsent)||!p->snd_wnd){
    _tracking=false;return;
  }
  const uint32_t t=millis();
  if(!_tracking||p->lastack!=_lastAck){
    _lastAck=p->lastack;_idleSince=t;_attempts=_localAttempts=0;
    _nextProbe=8;_tracking=true;return;
  }
  const uint32_t age=t-_idleSince;
  if(age>_maxAck)_maxAck=age;
  if(age<_nextProbe)return;
  // A local interface queue can run out of space before anything is on
  // the wire. Let lwIP retry its own queued bytes without waiting a timer tick.
  if(!p->unacked){
    if(_localAttempts<8){
      ++_localAttempts;++_outputRetries;_nextProbe=age+20;
      tcp_output(p);
    }
    return;
  }
  if(_attempts>=3||(p->flags&(TF_INFR|TF_RTO))||
     age<(_attempts==0?65u:_attempts==1?175u:365u))return;
  // The SDK may still own the segment. A refusal is not a retransmission.
  // Rate-limit subsequent checks and leave normal TCP recovery in charge.
  _nextProbe=age+20;
  if(tcp_rexmit(p)==ERR_OK){++_attempts;++_probes;tcp_output(p);}
  else ++_busyProbes;
}

bool NetworkWebSocketLink::wireWrite(WiFiClient &client, const uint8_t *data,
                                    size_t length, uint32_t started, uint32_t timeoutMs) {
  size_t written = 0;
  while (written < length) {
    if (WiFi.status()!=WL_CONNECTED || !client.connected()) return false;
    if(&client==&_client)pollAck();
    if (uint32_t(millis()-started) >= timeoutMs) { ++_stats.writeTimeouts; return false; }
    const int room = client.availableForWrite();
    if (room > 0) {
      const size_t count = min(size_t(room), length-written);
      const size_t sent = client.write(data+written, count);
      if (sent > count) return false;
      written += sent; _stats.wireTxBytes += sent;
    }
    if (written < length) yield();  // Let the SDK process ACKs without a fixed tick.
  }
  return true;
}

bool NetworkWebSocketLink::handshakeLine() {
  _httpLine[_httpUsed] = 0;
  if (!_httpLines++) {
    _httpRequest = !strcmp(_httpLine, "GET /ws HTTP/1.1");
    return _httpRequest;
  }
  if (!_httpUsed) return finishHandshake();
  if (_httpLine[0] == ' ' || _httpLine[0] == '\t') return false;
  char *colon = strchr(_httpLine, ':');
  if (!colon) return false;
  *colon = 0;
  for (const char *p = _httpLine; *p; ++p) {
    const unsigned char c = *p;
    if (!isalnum(c) && !strchr("!#$%&'*+-.^_`|~", c)) return false;
  }
  char *value = colon+1;
  while (*value == ' ' || *value == '\t') ++value;
  char *end = value+strlen(value);
  while (end > value && (end[-1] == ' ' || end[-1] == '\t')) *--end = 0;
  if (!strcasecmp(_httpLine, "Host")) {
    if (_httpHost || !*value) return false;
    _httpHost = true;
  } else if (!strcasecmp(_httpLine, "Upgrade")) {
    _httpUpgrade |= token(value, "websocket");
  } else if (!strcasecmp(_httpLine, "Connection")) {
    _httpConnection |= token(value, "Upgrade");
  } else if (!strcasecmp(_httpLine, "Sec-WebSocket-Version")) {
    if (_httpVersion || strcmp(value, "13")) return false;
    _httpVersion = true;
  } else if (!strcasecmp(_httpLine, "Sec-WebSocket-Key")) {
    if (_httpKey || !validKey(value)) return false;
    memcpy(_key, value, 25); _httpKey = true;
  } else if (!strcasecmp(_httpLine, "Content-Length")) {
    if (strcmp(value, "0")) return false;
  } else if (!strcasecmp(_httpLine, "Transfer-Encoding")) return false;
  return true;
}

bool NetworkWebSocketLink::finishHandshake() {
  if (!_httpRequest || !_httpHost || !_httpUpgrade || !_httpConnection || !_httpVersion || !_httpKey) return false;
  char accept[29], response[192];
  if (!acceptKey(_key, accept)) return false;
  const int length = snprintf(response, sizeof(response),
    "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", accept);
  if (length <= 0 || size_t(length) >= sizeof(response)) return false;
  if (!wireWrite(_candidate, reinterpret_cast<const uint8_t *>(response), size_t(length), millis(), 250)) return false;
  _client = _candidate;
  _candidate = WiFiClient();
  _candidateActive = false;
  _connected = true;
  ++_epoch; ++_stats.connects;
  resetInput();
  return true;
}

void NetworkWebSocketLink::pollHandshake() {
  if (!_candidateActive) return;
  if (!_candidate.connected() || uint32_t(millis()-_candidateSince) >= InputTimeoutMs) {
    ++_stats.handshakeErrors; rejectCandidate(); return;
  }
  unsigned budget = 512;
  while (_candidateActive && budget-- && _candidate.available()) {
    const int next = _candidate.read();
    if (next < 0) break;
    const uint8_t c = uint8_t(next);
    if (++_httpTotal > HttpLimit) { ++_stats.handshakeErrors; rejectCandidate(); break; }
    if (c == '\n') {
      if (!_httpCR || !handshakeLine()) { ++_stats.handshakeErrors; rejectCandidate(); break; }
      _httpUsed = 0; _httpCR = false;
    } else if (c == '\r') {
      if (_httpCR) { ++_stats.handshakeErrors; rejectCandidate(); break; }
      _httpCR = true;
    } else {
      if (_httpCR || (c < 32 && c != '\t') || c == 127 || _httpUsed >= HeaderLineCapacity-1) {
        ++_stats.handshakeErrors; rejectCandidate(); break;
      }
      _httpLine[_httpUsed++] = char(c);
    }
  }
}

bool NetworkWebSocketLink::utf8Byte(uint8_t value, uint8_t &need, uint8_t &low, uint8_t &high) {
  if (need) {
    if (value < low || value > high) return false;
    --need; low = 0x80; high = 0xBF; return true;
  }
  low = 0x80; high = 0xBF;
  if (value < 0x80) return true;
  if (value >= 0xC2 && value <= 0xDF) { need = 1; return true; }
  if (value >= 0xE0 && value <= 0xEF) {
    need = 2; if (value == 0xE0) low = 0xA0; if (value == 0xED) high = 0x9F; return true;
  }
  if (value >= 0xF0 && value <= 0xF4) {
    need = 3; if (value == 0xF0) low = 0x90; if (value == 0xF4) high = 0x8F; return true;
  }
  return false;
}

bool NetworkWebSocketLink::validClose(const uint8_t *data, size_t length) {
  if (length == 1) return false;
  if (length >= 2) {
    const uint16_t code = uint16_t(data[0]) << 8 | data[1];
    if (code < 1000 || code >= 5000 || code == 1004 || code == 1005 || code == 1006 || code == 1015 ||
        (code >= 1016 && code < 3000)) return false;
    uint8_t need=0, low=0x80, high=0xBF;
    for (size_t i=2; i<length; ++i) if (!utf8Byte(data[i], need, low, high)) return false;
    if (need) return false;
  }
  return true;
}

// Adapted upstream createHeader() server-side form: FIN, no masking, up to
// 65535 bytes. Data frames include their header in a <=1460-byte wire write.
size_t NetworkWebSocketLink::frameHeader(uint8_t *header, uint8_t opcode, size_t length) {
  header[0] = uint8_t(0x80 | opcode);
  if (length < 126) { header[1] = uint8_t(length); return 2; }
  header[1] = 126; header[2] = uint8_t(length >> 8); header[3] = uint8_t(length); return 4;
}

bool NetworkWebSocketLink::sendFrame(uint8_t opcode, const uint8_t *data, size_t length, uint32_t timeoutMs) {
  if (!connected() || !timeoutMs || length > TxCapacity) return false;
  uint8_t header[4];
  const size_t headerSize = frameHeader(header, opcode, length);
  const uint32_t started = millis();
  if (data == _tx+TxPrefix) {
    // TCP_NODELAY would otherwise emit a tiny header write followed by a
    // payload crossing the MSS boundary. The reserved prefix lets lwIP copy
    // one contiguous frame without a second buffer or any payload conversion.
    uint8_t *frame = _tx+TxPrefix-headerSize;
    memcpy(frame, header, headerSize);
    return wireWrite(_client, frame, headerSize+length, started, timeoutMs);
  }
  return wireWrite(_client, header, headerSize, started, timeoutMs) &&
         (!length || wireWrite(_client, data, length, started, timeoutMs));
}

void NetworkWebSocketLink::protocolError(uint16_t closeCode) {
  ++_stats.protocolErrors;
  const uint8_t code[2] = {uint8_t(closeCode >> 8), uint8_t(closeCode)};
  if (connected() && sendFrame(8, code, sizeof(code), 100)) _client.flush(50);
  disconnectClient();
}

bool NetworkWebSocketLink::decodeFrameHeader() {
  const uint8_t first = _header[0], second = _header[1];
  _fin = first & 0x80; _opcode = first & 15;
  const uint8_t marker = second & 127;
  if ((first & 0x70) || !(second & 0x80) ||
      !(_opcode == 0 || _opcode == 1 || _opcode == 2 || _opcode == 8 || _opcode == 9 || _opcode == 10)) {
    protocolError(); return false;
  }
  if (marker == 127) { ++_stats.rxOverflow; protocolError(1009); return false; }
  _frameLength = marker == 126 ? uint32_t(_header[2]) << 8 | _header[3] : marker;
  if (marker == 126 && _frameLength < 126) { protocolError(); return false; }
  if (_opcode >= 8) {
    if (!_fin || _frameLength > 125 || (_opcode == 8 && _frameLength == 1)) { protocolError(); return false; }
  } else {
    if (_opcode == 0) {
      if (!_fragmentOpcode) { protocolError(); return false; }
    } else {
      if (_fragmentOpcode) { protocolError(); return false; }
      _messageLength = 0; _utf8Need = 0; _utf8Low = 0x80; _utf8High = 0xBF;
    }
    if (_frameLength > RxCapacity-_rxSize || _frameLength > RxCapacity-_messageLength) {
      ++_stats.rxOverflow; protocolError(1009); return false;
    }
    if (_opcode && !_fin) { _fragmentOpcode = _opcode; _fragmentSince = millis(); }
  }
  const size_t maskAt = marker == 126 ? 4 : 2;
  memcpy(_mask, _header+maskAt, 4);
  _frameRead = 0; _frameReady = true;
  return true;
}

bool NetworkWebSocketLink::finishFrame() {
  if (_opcode >= 8) {
    if (_opcode == 9) {
      ++_stats.pings;
      if (!sendFrame(10, _control, _frameLength, 250)) { failPacket(); return false; }
      ++_stats.pongs;
    } else if (_opcode == 8) {
      if (!validClose(_control, _frameLength)) { protocolError(); return false; }
      ++_stats.peerCloses;
      if (sendFrame(8, _control, _frameLength, 100)) _client.flush(50);
      disconnectClient(); return false;
    }
  } else if (_fin) {
    const uint8_t messageOpcode = _opcode ? _opcode : _fragmentOpcode;
    if (messageOpcode == 1 && _utf8Need) { protocolError(1007); return false; }
    _rxReady = _rxSize;  // Commit only a complete, validated message.
    _stats.rxBytes += _messageLength;
    _stats.rxHighWater = max(_stats.rxHighWater, uint32_t(_rxReady));
    _fragmentOpcode = 0; _messageLength = 0;
  }
  _headerUsed = 0; _headerNeeded = 2; _frameReady = false;
  return true;
}

void NetworkWebSocketLink::pollFrames() {
  if (!connected()) return;
  if ((_headerUsed && uint32_t(millis()-_frameSince) >= InputTimeoutMs) ||
      (_fragmentOpcode && uint32_t(millis()-_fragmentSince) >= InputTimeoutMs)) {
    protocolError(); return;
  }
  unsigned budget = 1024;
  while (connected() && budget-- && _client.available()) {
    const int next = _client.read();
    if (next < 0) break;
    if (!_frameReady) {
      if (!_headerUsed) _frameSince = millis();
      _header[_headerUsed++] = uint8_t(next);
      if (_headerUsed == 2) {
        const uint8_t marker = _header[1] & 127;
        if ((_header[0] & 0x70) || !(_header[1] & 0x80)) { protocolError(); return; }
        if (marker == 127) { ++_stats.rxOverflow; protocolError(1009); return; }
        _headerNeeded = uint8_t(2 + (marker == 126 ? 2 : marker == 127 ? 8 : 0) + 4);
      }
      if (_headerUsed == _headerNeeded) {
        if (!decodeFrameHeader()) return;
        if (!_frameLength && !finishFrame()) return;
      }
    } else {
      const uint8_t value = uint8_t(next) ^ _mask[_frameRead & 3];
      if (_opcode >= 8) _control[_frameRead] = value;
      else {
        const uint8_t messageOpcode = _opcode ? _opcode : _fragmentOpcode;
        if (messageOpcode == 1 && !utf8Byte(value, _utf8Need, _utf8Low, _utf8High)) { protocolError(1007); return; }
        _rx[(_rxHead+_rxSize) % RxCapacity] = value;
        ++_rxSize; ++_messageLength;
      }
      if (++_frameRead == _frameLength && !finishFrame()) return;
    }
  }
}

void NetworkWebSocketLink::poll() {
  if (!_started || _insidePoll) return;
  _insidePoll = true; ++_stats.polls;
  if (_connected && !_client.connected()) disconnectClient();
  // One accept per poll bounds work even if several peers are connecting.
  if (_server.hasClient()) {
    WiFiClient incoming = _server.accept();
    if (connected() || _candidateActive || _packetOpen) {
      ++_stats.rejectedClients; incoming.abort();
    } else {
      _candidate = incoming; _candidate.setSync(false); _candidate.setNoDelay(_noDelay);
      _candidate.setTimeout(40);
      _candidateActive = true; _candidateSince = millis(); resetHandshake();
    }
  }
  pollHandshake();
  pollFrames();
  _insidePoll = false;
  yield();  // One cooperative SDK turn, without a fixed millisecond pause.
}

int NetworkWebSocketLink::read() {
  if (!_rxReady) return -1;
  const uint8_t byte = _rx[_rxHead];
  _rxHead = (_rxHead+1) % RxCapacity; --_rxReady; --_rxSize;
  return byte;
}

void NetworkWebSocketLink::failPacket() {
  ++_stats.txErrors; _packetError = true; _lastPacketOK = false;
  _stats.droppedTxBytes += _txUsed; _txUsed = 0;
  disconnectClient();
}

bool NetworkWebSocketLink::sendPending(uint32_t timeoutMs) {
  if (!_txUsed) return !_packetError && connected() && _epoch == _packetEpoch;
  if (!_packetOpen || _packetError || !connected() || _epoch != _packetEpoch) { failPacket(); return false; }
  const size_t length = _txUsed;
  if (!sendFrame(2, _tx+TxPrefix, length, timeoutMs)) { failPacket(); return false; }
  _txUsed = 0; _stats.txBytes += length; ++_stats.framesTx;
  poll(); return !_packetError && connected() && _epoch == _packetEpoch;
}

size_t NetworkWebSocketLink::write(const uint8_t *data, size_t length) {
  if (!data || !length) return 0;
  if (!connected()) { ++_stats.txErrors; _lastPacketOK = false; return 0; }
  if (!_packetOpen) { _packetOpen = true; _packetEpoch = _epoch; _packetError = false; _lastPacketOK = true; }
  const uint32_t started = millis();
  size_t copied = 0;
  while (copied < length) {
    if (_packetError || !connected() || _epoch != _packetEpoch) return copied;
    const size_t count = min(TxCapacity-_txUsed, length-copied);
    memcpy(_tx+TxPrefix+_txUsed, data+copied, count);
    _txUsed += count; copied += count; _stats.acceptedBytes += count;
    if (_txUsed == TxCapacity) {
      const uint32_t elapsed = millis()-started;
      if (elapsed >= OutputTimeoutMs) { ++_stats.writeTimeouts; failPacket(); return copied-count; }
      if (!sendPending(OutputTimeoutMs-elapsed)) return copied-count;
    }
  }
  return copied;
}

void NetworkWebSocketLink::flush() { poll(); }

bool NetworkWebSocketLink::endPacket(uint32_t timeoutMs) {
  if (!_packetOpen) return connected() && _lastPacketOK;
  bool ok = timeoutMs && !_packetError && connected() && _epoch == _packetEpoch;
  if (ok) ok = sendPending(timeoutMs);
  if (!ok && _txUsed) failPacket();
  _packetOpen = false; _lastPacketOK = ok; _stats.lastDrainAck = 0; ++_stats.endPackets;
  return ok;
}

bool NetworkWebSocketLink::drain(uint32_t timeoutMs) {
  const uint32_t started = millis();
  _stats.lastDrainAck = 0;
  if (!timeoutMs || !endPacket(timeoutMs)) return false;
  const uint32_t elapsed = millis()-started;
  if (elapsed >= timeoutMs || !connected()) { ++_stats.drainTimeouts; return false; }
  const uint32_t savedEpoch = _epoch;
  const bool acked = _client.flush(timeoutMs-elapsed);
  poll();
  if (!acked || !connected() || savedEpoch != _epoch) { ++_stats.drainTimeouts; return false; }
  _stats.lastDrainAck = 1;
  return true;
}
