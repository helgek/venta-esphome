#pragma once
// Permanent operation: this firmware itself is selected for the next start. Set only by boot_b136.h,
// after a healthy minute and the owner's choice. The checks of the untouched original then accept
// this selection as well; every return first selects the original again and verifies that strictly.
namespace venta_b138 {inline bool staying=false;}
