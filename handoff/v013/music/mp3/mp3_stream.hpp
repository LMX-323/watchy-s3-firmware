#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include "dr_mp3.h"

namespace watchy_music {
// Local-file adapter for the existing 44.1 kHz, 16 bit stereo I2S route.
// File ownership remains with the caller; close() before closing the File.
// No filesystem paths, metadata artwork, whole-file decoding or seek tables.
// Decoding is synchronous; the normal player retains its I/O/time/power guards.
template<class Reader> class Mp3Stream {
 public:
  static constexpr unsigned kOutputRate=44100;
  static constexpr unsigned kMaxOutputFrames=512;
  static constexpr std::size_t kMaxDecoderBuffer=32768;
  static constexpr std::size_t kMaxReadBudget=65536;
  static constexpr std::size_t kMaxOpenBudget=131072;
 private:
  static constexpr unsigned kNativeBatch=128;
  Reader* reader_=nullptr;
  drmp3* decoder_=nullptr;
  void* dataAllocation_=nullptr;
  std::size_t length_=0,budget_=0;
  unsigned seekBudget_=0,nativeFrames_=0,nativeCursor_=0,rate_=0,channels_=0,phase_=0;
  int16_t native_[kNativeBatch*2]{},a_[2]{},b_[2]{};
  bool initialized_=false,failed_=false,primed_=false,last_=false,done_=false;

  static Mp3Stream& self(void* p){return *static_cast<Mp3Stream*>(p);}
  // The pinned decoder requires a single expandable compressed-data buffer.
  // Metadata callbacks are disabled so large tags are skipped, not allocated.
  static void* alloc(std::size_t n,void* p){
    auto& s=self(p);
    if(!n||n>kMaxDecoderBuffer||s.dataAllocation_){s.failed_=true;return nullptr;}
    s.dataAllocation_=std::malloc(n);
    if(!s.dataAllocation_)s.failed_=true;
    return s.dataAllocation_;
  }
  static void release(void* q,void* p){
    auto& s=self(p);
    if(!q)return;
    if(q!=s.dataAllocation_){s.failed_=true;return;}
    std::free(q);s.dataAllocation_=nullptr;
  }
  static void* resize(void* q,std::size_t n,void* p){
    auto& s=self(p);
    if(!q)return alloc(n,p);
    if(q!=s.dataAllocation_||n>kMaxDecoderBuffer){s.failed_=true;return nullptr;}
    if(!n){release(q,p);return nullptr;}
    void* out=std::realloc(q,n);
    if(!out){s.failed_=true;return nullptr;}
    s.dataAllocation_=out;return out;
  }
  static std::size_t readBytes(void* p,void* output,std::size_t requested){
    auto& s=self(p);
    if(!s.reader_||s.failed_||!output)return 0;
    const auto pos=std::size_t(s.reader_->position());
    if(pos>s.length_){s.failed_=true;return 0;}
    const auto remaining=s.length_-pos;
    const auto take=requested<remaining?requested:remaining;
    if(take>s.budget_){s.failed_=true;return 0;}
    if(!take)return 0;
    const auto got=std::size_t(s.reader_->read(static_cast<uint8_t*>(output),take));
    if(got!=take||std::size_t(s.reader_->position())!=pos+got){s.failed_=true;return 0;}
    s.budget_-=got;return got;
  }
  static drmp3_bool32 seekBytes(void* p,int offset,drmp3_seek_origin origin){
    auto& s=self(p);
    if(!s.reader_||s.failed_||!s.seekBudget_){s.failed_=true;return DRMP3_FALSE;}
    --s.seekBudget_;
    int64_t base=0;
    if(origin==DRMP3_SEEK_CUR)base=s.reader_->position();
    else if(origin==DRMP3_SEEK_END)base=s.length_;
    else if(origin!=DRMP3_SEEK_SET){s.failed_=true;return DRMP3_FALSE;}
    const int64_t pos=base+int64_t(offset);
    if(pos<0||uint64_t(pos)>s.length_)return DRMP3_FALSE;
    if(!s.reader_->seek(uint32_t(pos))||uint64_t(s.reader_->position())!=uint64_t(pos)){s.failed_=true;return DRMP3_FALSE;}
    return DRMP3_TRUE;
  }
  static drmp3_bool32 tellBytes(void* p,drmp3_int64* pos){
    auto& s=self(p);
    if(!s.reader_||s.failed_||!pos)return DRMP3_FALSE;
    *pos=drmp3_int64(s.reader_->position());
    return *pos>=0&&uint64_t(*pos)<=s.length_?DRMP3_TRUE:DRMP3_FALSE;
  }
  static bool validRate(unsigned r){
    switch(r){case 8000:case 11025:case 12000:case 16000:case 22050:case 24000:
      case 32000:case 44100:case 48000:return true;default:return false;}
  }
  static int16_t attenuateSample(int16_t v){return int16_t(int32_t(v)/12);}
  int fetchNative(int16_t out[2]){
    if(failed_)return -1;
    if(nativeCursor_==nativeFrames_){
      const auto got=drmp3_read_pcm_frames_s16(decoder_,kNativeBatch,native_);
      if(failed_||got>kNativeBatch){failed_=true;return -1;}
      // Do not output any block whose source switches sample format midstream.
      if(decoder_->mp3FrameChannels!=channels_||decoder_->mp3FrameSampleRate!=rate_){
        failed_=true;return -1;
      }
      if(!got){
        // A decoder that stopped for any non-EOF/non-gapless reason is an error.
        const bool gaplessEnd=decoder_->totalPCMFrameCount!=UINT64_MAX&&
          decoder_->totalPCMFrameCount>decoder_->paddingInPCMFrames&&
          decoder_->currentPCMFrame>=decoder_->totalPCMFrameCount-decoder_->paddingInPCMFrames;
        if(!decoder_->atEnd&&!gaplessEnd){failed_=true;return -1;}
        // A declared total that was not reached indicates a truncated stream.
        if(decoder_->totalPCMFrameCount!=UINT64_MAX&&!gaplessEnd){failed_=true;return -1;}
        return 0;
      }
      nativeFrames_=unsigned(got);nativeCursor_=0;
    }
    const unsigned i=nativeCursor_++*channels_;
    out[0]=attenuateSample(native_[i]);
    out[1]=channels_==2?attenuateSample(native_[i+1]):out[0];
    return 1;
  }
  static int16_t blend(int16_t a,int16_t b,unsigned phase){
    // Native samples are already attenuated. The max signed product
    // 5461 * 44099 fits int32 without saturating or introducing float.
    return int16_t(int32_t(a)+(int32_t(b)-int32_t(a))*int32_t(phase)/int32_t(kOutputRate));
  }
 public:
  Mp3Stream()=default;
  ~Mp3Stream(){close();}
  Mp3Stream(const Mp3Stream&)=delete;Mp3Stream& operator=(const Mp3Stream&)=delete;
  bool open(Reader& file){
    close();
    const uint64_t size=file.size();
    if(size<10||size>UINT32_C(0x7fffffff)||!file.seek(0))return false;
    reader_=&file;length_=std::size_t(size);budget_=kMaxOpenBudget;seekBudget_=96;
    decoder_=new(std::nothrow) drmp3{};
    if(!decoder_){close();return false;}
    const drmp3_allocation_callbacks callbacks={this,alloc,resize,release};
    initialized_=drmp3_init(decoder_,readBytes,seekBytes,tellBytes,nullptr,this,&callbacks)!=0;
    if(!initialized_||failed_){close();return false;}
    rate_=decoder_->sampleRate;channels_=decoder_->channels;
    if(!validRate(rate_)||(channels_!=1&&channels_!=2)){close();return false;}
    return true;
  }
  void close(){
    if(decoder_&&initialized_)drmp3_uninit(decoder_);
    // drmp3_init may fail before reaching its normal cleanup.
    if(dataAllocation_){std::free(dataAllocation_);dataAllocation_=nullptr;}
    delete decoder_;decoder_=nullptr;reader_=nullptr;
    length_=budget_=seekBudget_=nativeFrames_=nativeCursor_=rate_=channels_=phase_=0;
    initialized_=failed_=primed_=last_=done_=false;
  }
  unsigned sourceRate()const{return rate_;}
  unsigned sourceChannels()const{return channels_;}
  // Positive = attenuated interleaved stereo frames, 0 = clean EOF,
  // -1 = failure (caller must discard this output and stop audio).
  int readStereo(int16_t* out,unsigned capacityFrames){
    if(!initialized_||failed_||!out||!capacityFrames||capacityFrames>kMaxOutputFrames)return -1;
    if(done_)return 0;
    budget_=kMaxReadBudget;seekBudget_=8;
    if(!primed_){
      const int first=fetchNative(a_);
      if(first<=0){done_=first==0;return first;}
      const int second=fetchNative(b_);
      if(second<0)return -1;
      if(!second){b_[0]=a_[0];b_[1]=a_[1];last_=true;}
      primed_=true;
    }
    unsigned written=0;
    while(written<capacityFrames){
      while(phase_>=kOutputRate){
        if(last_){done_=true;return int(written);}
        phase_-=kOutputRate;a_[0]=b_[0];a_[1]=b_[1];
        const int next=fetchNative(b_);
        if(next<0)return -1;
        if(!next){b_[0]=a_[0];b_[1]=a_[1];last_=true;}
      }
      out[written*2]=blend(a_[0],b_[0],phase_);
      out[written*2+1]=blend(a_[1],b_[1],phase_);
      ++written;phase_+=rate_;
    }
    return int(written);
  }
};
}
