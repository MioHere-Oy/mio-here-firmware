#include "../firmware/common/MioHerePairingPolicy.h"
#include <assert.h>
int main() {
 MioHerePairingPolicy p;
 assert(p.physicalReset(1)); assert(p.physicalReset(5));
 assert(!p.physicalReset(0)); assert(!p.physicalReset(4)); assert(!p.physicalReset(2));
 p.begin(true,0); assert(p.owner());assert(!p.request(1,100));
 p.begin(false,0); assert(p.window(119999));assert(!p.window(120000));
 assert(p.request(1,100));assert(!p.request(2,101));assert(p.pending(1));
 assert(!p.complete(2,true,true,102));assert(p.pending(1));
 assert(!p.complete(1,true,false,103));assert(!p.owner());
 assert(p.request(2,104));assert(p.complete(2,true,true,105));assert(p.owner());assert(!p.request(3,106));
 p.begin(false,0);assert(p.request(3,119999));assert(p.complete(3,true,true,130001));
 p.begin(false,0);assert(p.request(3,1));assert(p.expired(30001));assert(!p.complete(3,true,true,30001));
 p.begin(false,0);assert(p.request(1,10));p.disconnect(1);assert(p.request(2,20));
 p.begin(false,0xfffffff0);assert(p.window(10));assert(p.request(1,10));assert(p.complete(1,true,true,11));
}
