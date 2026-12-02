#pragma once

#include <HTTPClient.h>
#include <vector>

class HttpResult {
public:
    bool success = false;        // Whether the request succeeded
    int statusCode = 0;          // HTTP status code (0 if network error)
    String errorMessage = "";    // Error description if success == false
    String response;             // Response body (empty on error)
    // WiFiClient& response;     // Response stream (valid if success == true)
    // WiFiClient dummy; 
    // BUG: stream mode doesn't work, at least with https

    HttpResult() : /* response(dummy) */ response("") {
    }
};

class HttpRequestManager
{
private:
    HTTPClient http;

    String BuildQueryString(const std::vector<std::pair<String, String>>& params) const;

public:
    HttpRequestManager() = default;
    ~HttpRequestManager() = default;

    [[nodiscard]] HttpResult Get(const String& url, const std::vector<std::pair<String, String>>& params = {}, const std::vector<std::pair<String, String>>& headers = {});
    [[nodiscard]] HttpResult Post(const String& url, const String& body = "", const std::vector<std::pair<String, String>>& headers = {});
};