#pragma once
// The ESPHome page only shows lines that arrive while it is open. When it is opened, the last lines are
// handed to it once more. Reads the ring only; nothing goes back into the log.
#include "log_b138.h"
#include "esphome/components/web_server/web_server.h"
#include "esphome/components/logger/logger.h"
#include <atomic>
namespace venta_log_b138 {
inline std::atomic<bool> page_opened{false};
// Asked first for every request, never answers one: it only notices that a page starts listening.
class Watch final:public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *request)const override{
    char b[AsyncWebServerRequest::URL_BUF_SIZE];
    if(request->url_to(b)=="/events")page_opened.store(true);
    return false;
  }
};
inline void watch(){static Watch w;esphome::web_server_base::global_web_server_base->add_handler_without_auth(&w);}
// Main loop only. A few lines per call, so that the values of the page are not held up.
inline void replay_tick(esphome::web_server::WebServer *page,uint32_t now){
  static Replay replay;
  if(page_opened.exchange(false))replay.start(ring().newest(),now);
  for(int i=0;i<3;++i){
    Line l;if(!replay.next(ring(),l,now))return;
    const uint8_t most=esphome::logger::global_logger->get_log_level();
    if(l.level>most&&!(l.level==Config&&most>=Info))continue;
    const auto text=again(l,ring().second(now));page->on_log(l.level,"venta",text.c_str(),text.size());
  }
}
}
