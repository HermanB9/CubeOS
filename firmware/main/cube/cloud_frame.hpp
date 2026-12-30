#pragma once
#include <cstdint>
#include <cstring>

namespace cube {
enum class FrameResult { Ignore, Invalid, Accept };

// The topic (including NUL) and the complete timestamped body are authenticated together.
template<class Verify>
FrameResult readFrame(const char *topic, const uint8_t *data, int len, bool retained,
                      uint64_t now, uint64_t last, Verify verify, char (&sample)[769], uint64_t &stamp){
    if(!data||retained||len<42||len>768)return FrameResult::Ignore;
    uint8_t input[816];
    size_t prefix=std::strlen(topic)+1;
    if(prefix+len-32>sizeof(input))return FrameResult::Invalid;
    std::memcpy(input,topic,prefix);
    std::memcpy(input+prefix,data,len-32);
    if(!verify(input,prefix+len-32,data+len-32))return FrameResult::Invalid;
    stamp=0;
    for(int k=0;k<8;k++)stamp=(stamp<<8)|data[k];
    if(stamp<=last)return FrameResult::Ignore;
    if(stamp>now+8||stamp+8<now)return FrameResult::Invalid;
    int length=len-40;
    if(std::memchr(data+8,0,length))return FrameResult::Invalid;
    std::memcpy(sample,data+8,length);
    sample[length]=0;
    return FrameResult::Accept;
}
}
