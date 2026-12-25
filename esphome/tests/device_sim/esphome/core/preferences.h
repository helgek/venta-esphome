#pragma once
#include <cstdint>
#include <map>
#include <vector>
// Queue in RAM as in the protected ESPHome source; writing leads to the firmware's own store.
namespace esphome{inline std::map<uint32_t,std::vector<uint8_t>> sim_queue;
struct ESPPreferenceObject{uint32_t key;bool save(const uint8_t*d,size_t n){sim_queue[key].assign(d,d+n);return true;}};
struct ESPPreferences{ESPPreferenceObject make_preference(size_t,uint32_t k,bool){return {k};}};inline ESPPreferences sim_prefs;inline ESPPreferences*global_preferences=&sim_prefs;}
