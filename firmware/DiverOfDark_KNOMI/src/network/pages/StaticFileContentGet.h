#pragma once
#include "AbstractPage.h"
#include "LittleFS.h"
#include <memory>
#include <new>

class StaticFileContentGet : public AbstractPage {
public:
  explicit StaticFileContentGet(httpd_handle_t server) : AbstractPage(server, HTTP_GET, "/fs/*") {}

  esp_err_t handler(httpd_req_t *req) override {
    String filename = String(req->uri);
    LV_LOG_INFO("Checking for filename %s", filename.c_str());
    filename = filename.substring(filename.indexOf("fs/") + 2);
    int idx = filename.indexOf('?');
    if (idx >= 0)
      filename = filename.substring(0, idx);
    idx = filename.indexOf('#');
    if (idx >= 0)
      filename = filename.substring(0, idx);

    if (!LittleFS.exists(filename)) {
      httpd_resp_send_404(req);
      return ESP_FAIL;
    }

    // only resources on FS are GIFs as of now
    httpd_resp_set_type(req, "image/gif");

    constexpr size_t chunkSize = 2048;
    std::unique_ptr<uint8_t[]> chunk(new(std::nothrow) uint8_t[chunkSize]);
    fs::File file = LittleFS.open(filename);
    if (!chunk || !file) return httpd_resp_send_500(req);
    size_t remaining = file.size();
    while (remaining) {
      const size_t count = file.read(chunk.get(), remaining < chunkSize ? remaining : chunkSize);
      if (!count || count > remaining ||
          httpd_resp_send_chunk(req, reinterpret_cast<const char *>(chunk.get()), count) != ESP_OK)
        return ESP_FAIL;
      remaining -= count;
    }
    return httpd_resp_send_chunk(req, nullptr, 0);
  }
};
