#pragma once

#include <string>

namespace oplus_displaycolor {

int readSysfsString(const std::string& path, std::string* out);
int writeSysfsString(const std::string& path, const std::string& value);

}  // namespace oplus_displaycolor
