#pragma once
#include "AbstractPage.h"
#include "../ThemeUpload.h"

class ApiUploadFileDelete : public AbstractPage {
private:
  UpdateProgress *updateProgress;

public:
  explicit ApiUploadFileDelete(httpd_handle_t server, UpdateProgress *progress)
      : AbstractPage(server, HTTP_DELETE, "/api/uploadFile") {
    this->updateProgress = progress;
  }

  esp_err_t handler(httpd_req_t *req) override {
    String filename;

    if (!streamReadMultipart(req, [&](const String &formData, const String &fn) {
          if (formData.equals("filename")) {
            return readString(&filename);
          }
          return (ReadCallback) nullptr;
        })) {
      return ESP_OK;
    }

    if (!ThemeUpload::optional(filename.c_str()))
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Not a custom icon");

    updateProgress->total = 1;
    updateProgress->current = 0;
    updateProgress->isInProgress = true;
    if (!updateProgress->waitForCanWrite()) {
      updateProgress->isInProgress = false;
      updateProgress->total = 0;
      return httpd_resp_send_500(req);
    }
    bool result = LittleFS.remove("/" + filename);
    updateProgress->isInProgress = false;
    updateProgress->total = 0;
    updateProgress->current = 0;

    httpd_resp_set_type(req, "text/plain");
    if (result)
      httpd_resp_sendstr(req, "OK");
    else
      httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "NOT_FOUND");

    return ESP_OK;
  }
};
