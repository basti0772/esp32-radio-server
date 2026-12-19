#pragma once
#include "RadioBrowserClient.h"
#include <string>

namespace rb {
// Abspielbare Zeilen tragen eine seitengebundene ID, keine URL.
char formatOf(const Station& row);
const Station* byId(const RadioBrowserClient& browser, const std::string& id);
std::string browse(RadioBrowserClient& browser, const std::string& menu,
                   long offset, long count, bool busy, bool singleStep=false,
                   const std::string& search={});
}  // namespace rb
