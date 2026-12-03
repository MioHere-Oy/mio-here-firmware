#include "../firmware/common/MioHereForegroundLease.h"
#include <assert.h>
int main() {
  MioHereForegroundLease lease;
  assert(!lease.active(0));assert(!lease.expired(10000)); lease.touch(100);
  assert(lease.active(6099));assert(!lease.active(6100));assert(lease.expired(6100));
  lease.touch(5000);assert(lease.active(10000));lease.stop();assert(!lease.active(5001));assert(!lease.expired(20000));
  lease.touch(0xfffffff0u);assert(lease.active(10));assert(!lease.active(6000));
  lease.stop();
  assert(lease.select(2,100));
  assert(lease.active(1000000)); // no timer wake-ups while idle
  assert(!lease.readable(1000000)); // old queue bytes are not a new delivery
  assert(lease.beginDelivery(1000000));
  assert(lease.readable(1005999));
  assert(lease.select(2,1005000)); // repeating the command cannot extend a batch
  assert(lease.beginDelivery(1005999)); // new traffic cannot extend it either
  assert(lease.expired(1006000));
  assert(!lease.readable(1006000));
  assert(!lease.beginDelivery(1006000));
  lease.stop();assert(!lease.pendingDelivery());
  lease.select(2,0xfffffff0u);lease.beginDelivery(0xfffffff0u);
  assert(lease.readable(10));assert(lease.expired(6000));
  lease.stop();lease.select(2,1);lease.beginDelivery(2);lease.drained();
  assert(lease.active(1000000));assert(!lease.readable(1000000));
  assert(!lease.select(3,1000000));assert(lease.eventMode());
  lease.touch(100);assert(!lease.eventMode());assert(lease.active(6099));
  assert(lease.expired(6100)); // original foreground semantics preserved
}
