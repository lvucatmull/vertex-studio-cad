#pragma once
#include <cstdint>
#include <stdexcept>
namespace studio {
// Advance only after the GPU frame has been accepted by the encoder.
// Wall-clock speed and encoder backpressure never choose the source frame.
class ExportSequence {
  int count_,fps_,accepted_=0;
public:
  ExportSequence(int count,int fps):count_(count),fps_(fps){if(count<1||count>2400||fps<1||fps>60)throw std::runtime_error("Invalid export timing");}
  int count()const{return count_;}int fps()const{return fps_;}int accepted()const{return accepted_;}
  bool complete()const{return accepted_==count_;}
  int frame()const{if(complete())throw std::runtime_error("Export is complete");return accepted_+1;}
  std::int64_t timestamp_us()const{return (std::int64_t(accepted_)*1000000+fps_/2)/fps_;}
  std::int64_t duration_us()const{return (std::int64_t(accepted_+1)*1000000+fps_/2)/fps_-timestamp_us();}
  void accept(int frame){if(complete()||frame!=this->frame())throw std::runtime_error("Out-of-order export frame");++accepted_;}
};
}
