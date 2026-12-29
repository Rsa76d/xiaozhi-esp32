// rsa: web API for the ported features (EQ, timer, reminders, RSS feeds, Wake-on-LAN).
#include "feat_web.h"

#include "board.h"
#include "config.h"
#include "feat_reminder_store.h"
#include "feat_rss_reader.h"
#include "feat_timer.h"
#include "feat_tools.h"
#include "feat_wol.h"
#include "rsa_codec.h"

#include <cJSON.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

RsaSimplexCodec* Codec() {
#if defined(AUDIO_I2S_METHOD_SIMPLEX) || defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
    return g_rsa_codec_ok ? static_cast<RsaSimplexCodec*>(Board::GetInstance().GetAudioCodec()) : nullptr;
#else
    return nullptr;
#endif
}

std::string Body(httpd_req_t* req) {
    std::string body;
    if (req->content_len <= 0 || req->content_len > 2048) return body;
    body.resize(req->content_len);
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, body.data() + got, req->content_len - got);
        if (r <= 0) return "";
        got += r;
    }
    return body;
}

std::string Field(const std::string& body, const char* key) {
    char raw[400] = {};
    if (httpd_query_key_value(body.c_str(), key, raw, sizeof(raw)) != ESP_OK) return "";
    std::string s;
    for (size_t i = 0; raw[i]; i++) {
        if (raw[i] == '+') {
            s += ' ';
        } else if (raw[i] == '%' && raw[i + 1] && raw[i + 2]) {
            char hex[3] = {raw[i + 1], raw[i + 2], 0};
            s += static_cast<char>(strtol(hex, nullptr, 16));
            i += 2;
        } else {
            s += raw[i];
        }
    }
    return s;
}

std::string Query(httpd_req_t* req, const char* key) {
    char q[256], v[128];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK &&
        httpd_query_key_value(q, key, v, sizeof(v)) == ESP_OK) {
        return v;
    }
    return "";
}

esp_err_t Text(httpd_req_t* req, const std::string& text, bool ok = true) {
    if (!ok) httpd_resp_set_status(req, "400 Bad Request");
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(req, text.c_str());
}

// GET /api/feat
esp_err_t FeatGet(httpd_req_t* req) {
    cJSON* j = cJSON_CreateObject();
    if (auto c = Codec()) {
        cJSON* eq = cJSON_AddArrayToObject(j, "eq");
        for (int g : c->GetEq()) cJSON_AddItemToArray(eq, cJSON_CreateNumber(g));
    }
    cJSON_AddStringToObject(j, "timer", CountdownTimer::GetInstance().FormatRemaining().c_str());
    std::vector<reminder::Item> items;
    reminder::List(items);
    cJSON* rem = cJSON_AddArrayToObject(j, "reminders");
    for (auto& it : items) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "text", it.text.c_str());
        cJSON_AddStringToObject(o, "when", reminder::WhenText(it.due).c_str());
        cJSON_AddItemToArray(rem, o);
    }
    cJSON* feeds = cJSON_AddArrayToObject(j, "feeds");
    for (auto& [key, f] : RsaRss().GetFeeds()) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "key", key.c_str());
        cJSON_AddStringToObject(o, "name", f.name.c_str());
        cJSON_AddStringToObject(o, "url", f.url.c_str());
        cJSON_AddStringToObject(o, "category", f.category.c_str());
        cJSON_AddItemToArray(feeds, o);
    }
    cJSON* pcs = cJSON_AddArrayToObject(j, "computers");
    for (auto& c : wol::LoadComputers()) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "key", c.key.c_str());
        cJSON_AddStringToObject(o, "name", c.name.c_str());
        cJSON_AddStringToObject(o, "mac", c.mac.c_str());
        cJSON_AddBoolToObject(o, "def", c.is_default);
        cJSON_AddItemToArray(pcs, o);
    }
    char* str = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, str ? str : "{}");
    cJSON_free(str);
    return err;
}

// POST /api/feat?a=<action>, form body
esp_err_t FeatPost(httpd_req_t* req) {
    const std::string a = Query(req, "a");
    const std::string body = Body(req);
    std::string error;

    if (a == "eq") {
        auto c = Codec();
        if (!c) return Text(req, "немає кодека", false);
        std::vector<int> g;
        std::string list = Field(body, "g");
        for (char* p = list.data(); *p;) {
            g.push_back(static_cast<int>(strtol(p, &p, 10)));
            if (*p == ',') p++; else break;
        }
        c->SetEq(g);
        return Text(req, "ok");
    }
    if (a == "timer") {
        int s = atoi(Field(body, "s").c_str());
        auto& t = CountdownTimer::GetInstance();
        if (s <= 0) return Text(req, t.Stop() ? "Таймер зупинено" : "Таймера немає");
        return Text(req, t.Start(s) ? "Таймер на " + t.FormatRemaining() : "Невірний час", true);
    }
    if (a == "rem_add") {
        reminder::Item added;
        std::string text = Field(body, "text"), at = Field(body, "at"), date = Field(body, "date");
        int minutes = atoi(Field(body, "minutes").c_str());
        bool ok = (!at.empty() || !date.empty()) ? reminder::AddAt(date, at, text, added, error)
                                                 : reminder::AddIn(minutes > 0 ? minutes : 10, text, added, error);
        return ok ? Text(req, reminder::DescribeItem(added)) : Text(req, error, false);
    }
    if (a == "rem_del") {
        return reminder::Remove(atoi(Field(body, "i").c_str()), error) ? Text(req, "ok") : Text(req, error, false);
    }
    if (a == "rss_add") {
        RssFeed f;
        f.name = Field(body, "name");
        f.url = Field(body, "url");
        f.category = Field(body, "category");
        std::string key;
        return RsaRss().AddFeed(f, "", &key) ? Text(req, "ok")
                                             : Text(req, "Не вдалося додати (назва/адреса або місце)", false);
    }
    if (a == "rss_del") {
        return RsaRss().DeleteFeed(Field(body, "key")) ? Text(req, "ok") : Text(req, "Не знайдено", false);
    }
    if (a == "rss_test") {
        return Text(req, RsaRss().ReadHeadlines(Field(body, "name"), 3));
    }
    if (a == "wol_add") {
        auto list = wol::LoadComputers();
        wol::Computer c;
        c.key = wol::NextKey(list);
        c.name = Field(body, "name");
        if (!wol::NormalizeMac(Field(body, "mac"), c.mac)) return Text(req, "Невірна MAC-адреса", false);
        std::string bc = Field(body, "bc");
        if (!bc.empty()) c.broadcast = bc;
        c.is_default = list.empty();
        list.push_back(c);
        return wol::SaveComputers(list, error) ? Text(req, "ok") : Text(req, error, false);
    }
    if (a == "wol_del" || a == "wol_def") {
        auto list = wol::LoadComputers();
        std::string key = Field(body, "key");
        if (a == "wol_del") {
            list.erase(std::remove_if(list.begin(), list.end(), [&](auto& c) { return c.key == key; }), list.end());
        } else {
            for (auto& c : list) c.is_default = c.key == key;
        }
        return wol::SaveComputers(list, error) ? Text(req, "ok") : Text(req, error, false);
    }
    if (a == "wol_wake") {
        wol::Computer c;
        return wol::Wake(Field(body, "key"), c, error) ? Text(req, "Пакет надіслано: " + c.name)
                                                       : Text(req, error, false);
    }
    return Text(req, "unknown action", false);
}

}  // namespace

void RegisterFeatureRoutes(httpd_handle_t server) {
    httpd_uri_t get = {};
    get.uri = "/api/feat";
    get.method = HTTP_GET;
    get.handler = FeatGet;
    httpd_register_uri_handler(server, &get);
    httpd_uri_t post = {};
    post.uri = "/api/feat";
    post.method = HTTP_POST;
    post.handler = FeatPost;
    httpd_register_uri_handler(server, &post);
}
