#pragma once
#include "../ThemeUpload.h"
#include "AbstractPage.h"

class ApiUploadFilePost : public AbstractPage {
  UpdateProgress *updateProgress;

public:
  explicit ApiUploadFilePost(httpd_handle_t server, UpdateProgress *progress)
      : AbstractPage(server, HTTP_POST, "/api/uploadFile") {
    this->updateProgress = progress;
  }

  esp_err_t handler(httpd_req_t *req) override {
    char type[128]{};
    auto read = [&](char *buf, size_t n) { return httpd_req_recv(req, buf, n); };
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        !ThemeUpload::receive(type, req->content_len, read, LittleFS, *updateProgress)) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "GIF upload rejected");
      return ESP_FAIL;
    }
    return httpd_resp_sendstr(req, "OK");
  }
};
