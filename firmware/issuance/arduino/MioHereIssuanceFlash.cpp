#include "MioHereIssuanceFlash.h"
#include <cstring>
extern "C" {
void flash_nrf5x_flush(void);
bool flash_nrf5x_erase(uint32_t address);
int flash_nrf5x_write(uint32_t destination, const void* source, uint32_t length);
}

bool MioHereIssuanceFlash::read(std::size_t offset, uint8_t* out, std::size_t count) const {
  if (!out || !range(offset,count)) return false;
  std::memcpy(out, reinterpret_cast<const void*>(kStart+offset),count);
  return true;
}
bool MioHereIssuanceFlash::erase(std::size_t offset, std::size_t count) {
  if (!range(offset,count) || offset%kPageSize || count%kPageSize) return false;
  uint8_t erased[128];std::memset(erased,0xff,sizeof(erased));
  for (std::size_t p=0;p<count;p+=kPageSize) {
    // Go through the framework cache. Raw fal_erase would leave a stale cached
    // copy of this page and could resurrect old bytes on the next flush.
    for(std::size_t i=0;i<kPageSize;i+=sizeof(erased))
      if(flash_nrf5x_write(kStart+offset+p+i,erased,sizeof(erased))!=sizeof(erased))return false;
    flash_nrf5x_flush();
  }
  flash_nrf5x_flush();
  const auto* bytes = reinterpret_cast<const uint8_t*>(kStart+offset);
  for (std::size_t i=0;i<count;i++) if (bytes[i]!=0xff) return false;
  return true;
}
bool MioHereIssuanceFlash::program(std::size_t offset, const uint8_t* data, std::size_t count) {
  if (!data || !range(offset,count)) return false;
  const auto* current = reinterpret_cast<const uint8_t*>(kStart+offset);
  for (std::size_t i=0;i<count;i++) if ((current[i]&data[i])!=data[i]) return false;
  if (flash_nrf5x_write(kStart+offset,data,count)!=static_cast<int>(count)) return false;
  flash_nrf5x_flush();
  return std::memcmp(current,data,count)==0;
}
