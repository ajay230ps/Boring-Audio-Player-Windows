#pragma once

#include <string>

namespace registry {
bool registerOpenWith(std::wstring& outMessage);
bool unregisterOpenWith(std::wstring& outMessage);
} // namespace registry
