#ifndef CURRENCY_CONVERTER_H
#define CURRENCY_CONVERTER_H

#include <string>

// rsa: converts money between currencies using the official daily rates of the
// National Bank of Ukraine (bank.gov.ua, UAH per unit). Call from a tool handler.
class CurrencyConverter {
public:
    struct Rate {
        std::string from;        // ISO 4217 code, e.g. "USD"
        std::string to;          // ISO 4217 code, e.g. "UAH"
        double amount = 1.0;     // converted amount expressed in `from`
        double rate = 0.0;       // how many `to` one `from` costs
        double converted = 0.0;  // amount * rate
        std::string date;        // rate date as DD.MM.YYYY
        std::string source;      // human readable source name
    };

    // Converts `amount` of `from` into `to`. On failure returns false and fills
    // `error` with a short Ukrainian message.
    static bool Convert(const std::string& from, const std::string& to, double amount, Rate& rate,
                        std::string& error);

    // Spoken-style summary for the assistant; read it to the user as it is.
    static std::string Describe(const Rate& rate);
};

#endif  // CURRENCY_CONVERTER_H
