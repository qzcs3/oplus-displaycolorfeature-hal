#pragma once

#include <cstdint>
#include <string>

namespace oplus_displaycolor {

int readSysfsString(const std::string& path, std::string* out);
int writeSysfsString(const std::string& path, const std::string& value);
bool parseStrictInt(const std::string& s, int32_t* out);

}  // namespace oplus_displaycolor
