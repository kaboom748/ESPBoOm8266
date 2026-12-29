// SPDX-License-Identifier: GPL-3.0-or-later
// V7/V4 fixed-point zoom FFT. Executed only on an explicit ZCAP or SPEC after
// BANK0 is disarmed and the original PLL, RX profile and PM are restored.
#pragma once
namespace V8 {
static void iqDecode(uint32_t word,int16_t& a,int16_t& b){
  a=int16_t(int((word&1023u)^512u)-512);
  b=int16_t(int(((word>>10)&1023u)^512u)-512);
}
static size_t zoomSpace(unsigned n,unsigned fft,unsigned count){
  // No power accumulation buffer for one FFT. With multiple FFTs, fft<=1024.
  // Allocate the imaginary component separately. This limits the biggest
  // FFT allocation to 10 KiB even when the Wi-Fi heap is fragmented.
  return fft*sizeof(int32_t)+(n==fft?0:count*sizeof(float))+count;
}
// Keep constants in flash: no initialized writable global may precede iqStorage.
static const int32_t ZOOM_FFT_ROOTS[11][2] PROGMEM = {
  {-1073741824, 0},          // exp(-j*2*pi/2), Q30
  {0, -1073741824},          // 4
  {759250125, -759250125},    // 8
  {992008094, -410903207},    // 16
  {1053110176, -209476638},   // 32
  {1068571464, -105245103},   // 64
  {1072448455, -52686014},    // 128
  {1073418433, -26350943},    // 256
  {1073660973, -13176464},    // 512
  {1073721611, -6588356},     // 1024
  {1073736771, -3294193},     // 2048
};
static const int32_t ZOOM_HANN_ROOTS[4][2] PROGMEM = {
  {1073415892, 26454260},     // exp(j*2*pi/(256-1)), Q30
  {1073660656, 13202248},     // exp(j*2*pi/(512-1)), Q30
  {1073721572, 6594796},      // 1024
  {1073736766, 3295803},      // 2048
};

static int32_t zoomRoundQ30(int64_t value) {
  // Division (rather than a signed right shift) defines negative rounding too.
  const int64_t half = int64_t(1) << 29;
  return int32_t((value + (value < 0 ? -half : half)) / (int64_t(1) << 30));
}

static void zoomFft(int32_t *re, int32_t *im, uint16_t n) {
  for (unsigned i = 1, j = 0; i < n; ++i) {
    unsigned bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      const int32_t r = re[i], q = im[i];
      re[i] = re[j]; im[i] = im[j];
      re[j] = r; im[j] = q;
    }
  }
  unsigned stage = 0;
  for (unsigned len = 2; len <= n; len <<= 1, ++stage) {
    const int32_t cr = int32_t(pgm_read_dword(&ZOOM_FFT_ROOTS[stage][0]));
    const int32_t ci = int32_t(pgm_read_dword(&ZOOM_FFT_ROOTS[stage][1]));
    int32_t wr = int32_t(1) << 30, wi = 0;
    const unsigned half = len >> 1;
    // Generate each twiddle only once per stage, then reuse across its groups.
    for (unsigned j = 0; j < half; ++j) {
      for (unsigned k = j; k < n; k += len) {
        const unsigned l = k + half;
        const int32_t tr = zoomRoundQ30(int64_t(re[l]) * wr - int64_t(im[l]) * wi);
        const int32_t ti = zoomRoundQ30(int64_t(re[l]) * wi + int64_t(im[l]) * wr);
        const int32_t ar = re[k], ai = im[k];
        // Scale every stage by 1/2. Wide intermediates avoid signed overflow.
        re[k] = int32_t((int64_t(ar) + tr) / 2);
        im[k] = int32_t((int64_t(ai) + ti) / 2);
        re[l] = int32_t((int64_t(ar) - tr) / 2);
        im[l] = int32_t((int64_t(ai) - ti) / 2);
      }
      const int32_t next = zoomRoundQ30(int64_t(wr) * cr - int64_t(wi) * ci);
      wi = zoomRoundQ30(int64_t(wr) * ci + int64_t(wi) * cr);
      wr = next;
    }
    yield(); // Post-capture work only; never inside the acquisition IRQ mask.
  }
}

static uint8_t zoomByte(float p){
    const float db = p > 1e-14f ? 10.0f * log10f(p) : -140.0f;
    int32_t encoded = int32_t((db + 140.0f) * 1.6f + 0.5f);
    if (encoded < 0) encoded = 0;
    if (encoded > 255) encoded = 255;
    return uint8_t(encoded);
}

// The workspace is an aligned, guarded allocation. On allocation failure the
// caller may fall back to RX2, with the full-precision browser FFT.
static uint8_t* zoomSpectrum(uint16_t nSamples,uint16_t nFft,uint16_t firstBin,
                             uint16_t binCount,uint8_t *scratch,int32_t *im,uint16_t &clipped,bool maximum=false){
  int32_t *re=reinterpret_cast<int32_t*>(scratch);
  float *power=reinterpret_cast<float*>(re+nFft);
  uint8_t *payload=reinterpret_cast<uint8_t*>(power+(nSamples==nFft?0:binCount));
  const int32_t scale = int32_t(1) << 20;
  const int32_t one = int32_t(1) << 30;
  const unsigned windowIndex = nFft == 256 ? 0 : nFft == 512 ? 1 : nFft == 1024 ? 2 : 3;
  const int32_t cr = int32_t(pgm_read_dword(&ZOOM_HANN_ROOTS[windowIndex][0]));
  const int32_t ci = int32_t(pgm_read_dword(&ZOOM_HANN_ROOTS[windowIndex][1]));
  const unsigned blocks = nSamples / nFft;
  // The FFT has been divided by n. Restore its normalization and divide the
  // original signed-10 counts by 512, then by sum(Hann) = (n-1)/2.
  const float normalized = float(nFft) / (512.0f * float(scale) * (float(nFft - 1) * 0.5f));
  const float powerScale = normalized * normalized / float(maximum ? 1u : blocks);
  if(blocks>1)memset(power,0,size_t(binCount)*sizeof(*power));
  clipped = 0;
  for (unsigned block = 0; block < blocks; ++block) {
    const unsigned base = block * nFft;
    int32_t sumA = 0, sumB = 0;
    for (unsigned j = 0; j < nFft; ++j) {
      int16_t a, b;
      iqDecode(iqStorage.words[base + j], a, b);
      sumA += a; sumB += b;
      if (a <= -256 || a >= 255 || b <= -256 || b >= 255) ++clipped;
    }
    const int32_t meanA = int32_t(int64_t(sumA) * scale / nFft);
    const int32_t meanB = int32_t(int64_t(sumB) * scale / nFft);
    int32_t wr = one, wi = 0;
    for (unsigned j = 0; j < nFft / 2; ++j) {
      int32_t window = int32_t((int64_t(one) - wr) / 2);
      if (window < 0) window = 0;
      if (window > one) window = one;
      // Symmetric Hann, denominator n-1, and unwindowed mean removal match JS.
      // Fill mirrored samples together: fewer rotations and exactly symmetric
      // coefficients, without allocating a separate window table.
      for (unsigned side = 0; side < 2; ++side) {
        const unsigned k = side ? nFft - 1 - j : j;
        int16_t a, b;
        iqDecode(iqStorage.words[base + k], a, b);
        re[k] = zoomRoundQ30((int64_t(a) * scale - meanA) * window);
        im[k] = zoomRoundQ30((int64_t(meanB) - int64_t(b) * scale) * window);
      }
      const int32_t next = zoomRoundQ30(int64_t(wr) * cr - int64_t(wi) * ci);
      wi = zoomRoundQ30(int64_t(wr) * ci + int64_t(wi) * cr);
      wr = next;
      if ((j & 127u) == 127u) yield();
    }
    zoomFft(re, im, nFft);
    for (unsigned j = 0; j < binCount; ++j) {
      const unsigned bin = (firstBin + j + nFft / 2) % nFft;
      const int64_t r = re[bin], q = im[bin];
      const float p=float(uint64_t(r*r)+uint64_t(q*q));
      if(blocks==1)payload[j]=zoomByte(p*powerScale);
      else if(maximum){if(p>power[j])power[j]=p;}
      else power[j]+=p;
      if((j&63u)==63u)yield();
    }
  }
  if(blocks>1)for(unsigned j=0;j<binCount;++j){
    payload[j]=zoomByte(power[j]*powerScale);
    if((j&63u)==63u)yield();
  }
  return payload;
}
} // namespace V8
