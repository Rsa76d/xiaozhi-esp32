// rsa: voice (MCP) tools for the features ported from the "mod music" fork:
// timer, reminders, RSS news, NBU currency rates, Wake-on-LAN and the equalizer.
#include "feat_tools.h"

#include "board.h"
#include "config.h"
#include "feat_currency.h"
#include "feat_reminder_notifier.h"
#include "feat_reminder_store.h"
#include "feat_rss_reader.h"
#include "feat_timer.h"
#include "feat_wol.h"
#include "mcp_server.h"
#include "rsa_codec.h"

#include <esp_log.h>

#define TAG "RsaTools"

RssReader& RsaRss() {
    static RssReader reader;
    return reader;
}

static RsaSimplexCodec* EqCodec() {
#if defined(AUDIO_I2S_METHOD_SIMPLEX) || defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
    return g_rsa_codec_ok ? static_cast<RsaSimplexCodec*>(Board::GetInstance().GetAudioCodec()) : nullptr;
#else
    return nullptr;
#endif
}

static std::string EqText(const std::vector<int>& g) {
    std::string t = "Еквалайзер (дБ): ";
    for (int i = 0; i < RsaSimplexCodec::kEqBands; i++) {
        if (i) t += ", ";
        t += std::to_string(RsaSimplexCodec::kEqFreqs[i]) + " Гц " + std::to_string(g[i]);
    }
    return t;
}

void RegisterFeatureTools() {
    auto& mcp = McpServer::GetInstance();

    RsaRss().Initialize();
    CountdownTimer::GetInstance().Install();
    reminder::StartNotifier();

    // ---------------------------------------------------------------- timer
    mcp.AddTool("self.timer.set",
                "Set a countdown timer. Convert the requested time into seconds: 1 minute = 60, "
                "5 minutes = 300, 1 hour = 3600. The remaining time is shown on the device screen "
                "and the device rings when it ends. Use self.timer.stop to cancel it and "
                "self.timer.get_remaining to check how much time is left.",
                PropertyList({Property("duration_seconds", kPropertyTypeInteger, 1, 86400)}),
                [](const PropertyList& p) -> ReturnValue {
                    auto& t = CountdownTimer::GetInstance();
                    if (!t.Start(p["duration_seconds"].value<int>())) {
                        return std::string("Помилка: не вдалося встановити таймер");
                    }
                    return "Таймер встановлено на " + t.FormatRemaining();
                });
    mcp.AddTool("self.timer.stop", "Stop and cancel the running countdown timer.", PropertyList(),
                [](const PropertyList&) -> ReturnValue {
                    return std::string(CountdownTimer::GetInstance().Stop() ? "Таймер зупинено"
                                                                             : "Активного таймера немає");
                });
    mcp.AddTool("self.timer.get_remaining", "Get how much time is left on the countdown timer.",
                PropertyList(), [](const PropertyList&) -> ReturnValue {
                    auto& t = CountdownTimer::GetInstance();
                    if (!t.IsRunning()) return std::string("Активного таймера немає");
                    return "Залишилось " + t.FormatRemaining();
                });

    // ---------------------------------------------------------------- reminders
    mcp.AddTool("self.reminder.add",
                "Set a reminder on the device itself: at that moment the device plays a sound and "
                "shows `text` on the screen. Use it whenever the user says \"нагадай\" / "
                "\"напомни\", e.g. \"нагадай через 10 хвилин вимкнути пральку\" or \"нагадай о "
                "22:40 подзвонити мамі\". `text` is the short action to remind about, in the user's "
                "words and without the time. Pass `minutes` for a delay (\"через півтори години\" "
                "= 90) and `at` as \"HH:MM\" for a clock time. Pass `date` for another day: "
                "\"today\", \"tomorrow\", \"післязавтра\", \"13.11\" or \"2026-11-13\"; with a date "
                "but no time the reminder is set for 09:00. This is not a calendar event, so just "
                "confirm the wording and the time to the user.",
                PropertyList({Property("text", kPropertyTypeString),
                              Property("minutes", kPropertyTypeInteger, 0, 0, 10080),
                              Property("at", kPropertyTypeString, std::string("")),
                              Property("date", kPropertyTypeString, std::string(""))}),
                [](const PropertyList& p) -> ReturnValue {
                    const std::string text = p["text"].value<std::string>();
                    const std::string at = p["at"].value<std::string>();
                    const std::string date = p["date"].value<std::string>();
                    const int minutes = p["minutes"].value<int>();
                    reminder::Item added;
                    std::string error;
                    bool ok = (!at.empty() || !date.empty())
                                  ? reminder::AddAt(date, at, text, added, error)
                                  : reminder::AddIn(minutes > 0 ? minutes : 10, text, added, error);
                    if (!ok) return "Помилка: " + error + ".";
                    return reminder::DescribeItem(added);
                });
    mcp.AddTool("self.reminder.list",
                "Read the reminders still waiting on the device, soonest first. The returned text "
                "is meant to be spoken.",
                PropertyList({Property("max_items", kPropertyTypeInteger, 5, 1, 10)}),
                [](const PropertyList& p) -> ReturnValue {
                    return reminder::Describe(p["max_items"].value<int>());
                });
    mcp.AddTool("self.reminder.remove",
                "Cancel reminders stored on the device (\"скасуй нагадування про пральку\", "
                "\"прибери всі нагадування\"). Pass `match` with the words the user used; only "
                "the first matching reminder is cancelled. Set `all` to true only when the user "
                "clearly wants every reminder gone.",
                PropertyList({Property("match", kPropertyTypeString, std::string("")),
                              Property("all", kPropertyTypeBoolean, false)}),
                [](const PropertyList& p) -> ReturnValue {
                    if (p["all"].value<bool>()) {
                        int n = reminder::RemoveAll();
                        if (n == 0) return std::string("Нагадувань не було.");
                        return "Прибрав усі нагадування: " + std::to_string(n) + ".";
                    }
                    reminder::Item removed;
                    std::string error;
                    if (!reminder::RemoveMatching(p["match"].value<std::string>(), removed, error)) {
                        return "Помилка: " + error + ".";
                    }
                    return "Прибрав нагадування: " + reminder::WhenText(removed.due) + " — " +
                           removed.text + ".";
                });

    // ---------------------------------------------------------------- news
    mcp.AddTool("self.rss.list_feeds",
                "List the RSS news feeds configured on the device. Use it when the user asks "
                "which news sources are available.",
                PropertyList(), [](const PropertyList&) -> ReturnValue {
                    auto feeds = RsaRss().GetFeeds();
                    if (feeds.empty()) {
                        return std::string("RSS-стрічки не налаштовані. Їх можна додати у вебінтерфейсі колонки.");
                    }
                    std::string r = "RSS-стрічки колонки:\n";
                    for (const auto& [key, feed] : feeds) {
                        r += "- " + feed.name;
                        if (!feed.category.empty()) r += " [" + feed.category + "]";
                        r += "\n";
                    }
                    return r;
                });
    mcp.AddTool("self.rss.read_latest",
                "Read the latest news headlines from one RSS feed aloud. Fetches the feed right "
                "now, so relay the returned headlines to the user. `feed` is the feed name, alias "
                "or category as spoken by the user (e.g. \"новини\", \"УНІАН\"). When the user did "
                "not name one, use \"новини\". `count` is how many headlines to read (1-10).",
                PropertyList({Property("feed", kPropertyTypeString),
                              Property("count", kPropertyTypeInteger, 5, 1, 10)}),
                [](const PropertyList& p) -> ReturnValue {
                    return RsaRss().ReadHeadlines(p["feed"].value<std::string>(), p["count"].value<int>());
                });

    // ---------------------------------------------------------------- currency
    mcp.AddTool("self.currency.convert",
                "Convert money between currencies using the official National Bank of Ukraine "
                "rates for today. Use it for exchange-rate questions and conversions, e.g. \"курс "
                "долара\", \"курс євро\", \"100 доларів у гривнях\", \"скільки злотих за 1000 "
                "гривень\". Pass ISO 4217 codes: гривня=UAH, долар=USD, євро=EUR, злотий=PLN, "
                "фунт=GBP. For a plain rate question keep `amount` at 1 and `to` at UAH. Read the "
                "returned text to the user.",
                PropertyList({Property("from", kPropertyTypeString),
                              Property("to", kPropertyTypeString, std::string("UAH")),
                              Property("amount", kPropertyTypeInteger, 1, 1, 1000000000)}),
                [](const PropertyList& p) -> ReturnValue {
                    CurrencyConverter::Rate rate;
                    std::string error;
                    if (!CurrencyConverter::Convert(p["from"].value<std::string>(), p["to"].value<std::string>(),
                                                    p["amount"].value<int>(), rate, error)) {
                        return "Помилка: " + error;
                    }
                    return CurrencyConverter::Describe(rate);
                });

    // ---------------------------------------------------------------- Wake-on-LAN
    mcp.AddTool("self.pc.wake",
                "Turn on a computer in the local network with Wake-on-LAN. Use it when the user "
                "asks to turn on, wake up or start a computer. Pass the computer name in `name`, "
                "or leave it empty to wake the default computer.",
                PropertyList({Property("name", kPropertyTypeString, std::string(""))}),
                [](const PropertyList& p) -> ReturnValue {
                    wol::Computer computer;
                    std::string error;
                    if (!wol::Wake(p["name"].value<std::string>(), computer, error)) {
                        return "Помилка: " + error;
                    }
                    return "Магічний пакет надіслано, вмикається «" + computer.name + "».";
                });
    mcp.AddTool("self.pc.list_computers",
                "List the computers saved for Wake-on-LAN with their names.", PropertyList(),
                [](const PropertyList&) -> ReturnValue {
                    auto computers = wol::LoadComputers();
                    if (computers.empty()) {
                        return std::string("Список комп'ютерів порожній: додайте комп'ютер у вебінтерфейсі колонки.");
                    }
                    std::string t = "Збережені комп'ютери: ";
                    for (size_t i = 0; i < computers.size(); i++) {
                        if (i) t += ", ";
                        t += computers[i].name;
                        if (computers[i].is_default) t += " (за замовчуванням)";
                    }
                    return t + ".";
                });

    // ---------------------------------------------------------------- equalizer
#if defined(AUDIO_I2S_METHOD_SIMPLEX) || defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
    {  // registered from the board constructor: do not touch Board::GetInstance() here
        mcp.AddTool("self.audio_speaker.get_eq",
                    "Get the 8-band speaker equalizer. Bands: 60, 125, 250, 500, 1000, 2000, 4000, "
                    "8000 Hz; gains in dB.",
                    PropertyList(), [](const PropertyList&) -> ReturnValue { return EqText(EqCodec()->GetEq()); });
        mcp.AddTool("self.audio_speaker.set_eq",
                    "Set the 8-band speaker equalizer, gain in dB for each band (-12..12): gain_60, "
                    "gain_125, gain_250, gain_500, gain_1000, gain_2000, gain_4000, gain_8000. 0 is "
                    "flat. Examples: more bass = raise 60/125/250; clearer voice = raise 2000/4000 "
                    "and cut 250. Call self.audio_speaker.get_eq first to keep the other bands.",
                    PropertyList({Property("gain_60", kPropertyTypeInteger, -12, 12),
                                  Property("gain_125", kPropertyTypeInteger, -12, 12),
                                  Property("gain_250", kPropertyTypeInteger, -12, 12),
                                  Property("gain_500", kPropertyTypeInteger, -12, 12),
                                  Property("gain_1000", kPropertyTypeInteger, -12, 12),
                                  Property("gain_2000", kPropertyTypeInteger, -12, 12),
                                  Property("gain_4000", kPropertyTypeInteger, -12, 12),
                                  Property("gain_8000", kPropertyTypeInteger, -12, 12)}),
                    [](const PropertyList& p) -> ReturnValue {
                        std::vector<int> g = {p["gain_60"].value<int>(),   p["gain_125"].value<int>(),
                                              p["gain_250"].value<int>(),  p["gain_500"].value<int>(),
                                              p["gain_1000"].value<int>(), p["gain_2000"].value<int>(),
                                              p["gain_4000"].value<int>(), p["gain_8000"].value<int>()};
                        EqCodec()->SetEq(g);
                        return EqText(EqCodec()->GetEq());
                    });
    }
#endif
    ESP_LOGI(TAG, "feature tools registered");
}
