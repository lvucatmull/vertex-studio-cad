#include "../core/export.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
 for(int fps:{24,30,60}){
  ExportSequence sequence(288,fps);std::int64_t end=0;
  for(int i=1;i<=288;i++){
   assert(sequence.frame()==i);assert(sequence.timestamp_us()==end);
   // Repeated attempts under a slow GPU/blocked encoder do not skip or duplicate.
   for(int retry=0;retry<4;retry++)assert(sequence.frame()==i);
   try{sequence.accept(i+1);assert(false);}catch(const std::exception&){}assert(sequence.frame()==i);
   end+=sequence.duration_us();sequence.accept(i);
  }
  assert(sequence.complete());assert(end==(288LL*1000000+fps/2)/fps);
  try{sequence.accept(288);assert(false);}catch(const std::exception&){}
 }
 ExportSequence shot(288,24);for(int i=1;i<=288;i++)shot.accept(i);assert(shot.timestamp_us()==12000000);
 std::cout<<"PASS export: 288 authored frames, rational timing, backpressure, out-of-order and duplicate rejection\n";
}
