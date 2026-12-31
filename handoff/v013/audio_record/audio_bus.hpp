#pragma once
#include <cstdint>
namespace watchy_audio {
enum class Owner:uint8_t {None,Recorder,Music};
class Lease {
  Owner owner_=Owner::None;
public:
  bool acquire(Owner o){if(o==Owner::None||owner_!=Owner::None)return false;owner_=o;return true;}
  bool release(Owner o){if(o==Owner::None||owner_!=o)return false;owner_=Owner::None;return true;}
  Owner owner()const{return owner_;}
};
}
