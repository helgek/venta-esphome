#include "backup_guard_b120.h"
#include "venta_backup_web_gate.h"
#include <cassert>
#include <iostream>
using esphome::venta_panel::backup_b120::Fresh;
int main(){
 Fresh f;assert(!f.valid(0));f.publish(true,100);assert(f.valid(100)&&f.valid(600));assert(!f.valid(601));
 f.publish(false,700);assert(!f.valid(700));f.publish(true,701);assert(f.valid(701));
 f.publish(true,0xfffffff0u);assert(f.valid(10));assert(!f.valid(600));
 venta_backup::MutationGate shared;
 {venta_backup::MutationGate::Lease transfer(shared);assert(transfer());
  venta_backup::MutationGate::Lease recovery(shared);assert(!recovery());
  venta_backup::MutationGate::Lease radio(shared);assert(!radio());}
 {venta_backup::MutationGate::Lease radio(shared);assert(radio());venta_backup::MutationGate::Lease transfer(shared);assert(!transfer());}
 {venta_backup::MutationGate::Lease transfer(shared);assert(transfer());}
 std::cout<<"B120 fresh readiness expiry, wrap, revocation and radio/recovery exclusion passed\n";
}
