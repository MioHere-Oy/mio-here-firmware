#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace ihere::security {
inline bool valid_miohere_device_id(const std::uint8_t* id,std::size_t size){
  if(!id||size!=22||std::memcmp(id,"MIOHERE-",8)||id[10]!='-'||id[15]!='-')return false;
  if(id[8]<'A'||id[8]>'Z'||id[9]<'A'||id[9]>'Z')return false;
  for(std::size_t i=11;i<22;i++)if(i!=15&&(id[i]<'0'||id[i]>'9'))return false;
  return true;
}
}
