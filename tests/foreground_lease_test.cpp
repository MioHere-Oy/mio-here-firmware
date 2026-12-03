#include "../firmware/common/MioHereForegroundLease.h"
#include <assert.h>
int main() {
  MioHereForegroundLease lease;
  assert(!lease.active(0));assert(!lease.expired(10000)); lease.touch(100);
  assert(lease.active(6099));assert(!lease.active(6100));assert(lease.expired(6100));
  lease.touch(5000);assert(lease.active(10000));lease.stop();assert(!lease.active(5001));assert(!lease.expired(20000));
  lease.touch(0xfffffff0u);assert(lease.active(10));assert(!lease.active(6000));
}
