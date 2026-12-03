#include "SysfsIo.h"

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

namespace oplus_displaycolor {

int readSysfsString(const std::string& path, std::string* out) {
    if (!out) {
        return -EINVAL;
    }
    out->clear();
    int fd = -1;
    do {
        fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        return -errno;
    }

    char buf[4096];
    std::string data;
    while (data.size() < 4096) {
        ssize_t n = ::read(fd, buf, sizeof(buf) - data.size());
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            int err = errno;
            ::close(fd);
            return -err;
        }
        if (n == 0) {
            break;
        }
        data.append(buf, static_cast<size_t>(n));
    }
    ::close(fd);

    while (!data.empty() &&
           (data.back() == '\n' || data.back() == '\r' ||
            data.back() == ' ' || data.back() == '\t')) {
        data.pop_back();
    }
    *out = std::move(data);
    return 0;
}

int writeSysfsString(const std::string& path, const std::string& value) {
    int fd = -1;
    do {
        fd = ::open(path.c_str(), O_WRONLY | O_TRUNC | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);

    if (fd < 0 && errno == EINVAL) {
        do {
            fd = ::open(path.c_str(), O_WRONLY | O_CLOEXEC);
        } while (fd < 0 && errno == EINTR);
    }
    if (fd < 0) {
        return -errno;
    }

    const char* ptr = value.data();
    size_t remaining = value.size();
    while (remaining > 0) {
        ssize_t n = ::write(fd, ptr, remaining);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            int err = errno;
            ::close(fd);
            return -err;
        }
        ptr += n;
        remaining -= static_cast<size_t>(n);
    }

    if (::close(fd) < 0) {
        return -errno;
    }
    return 0;
}

bool parseStrictInt(const std::string& s, int32_t* out) {
    if (!out) {
        return false;
    }
    const char* p = s.c_str();
    while (*p && std::isspace(static_cast<unsigned char>(*p))) {
        ++p;
    }
    if (*p == '\0') {
        return false;
    }
    errno = 0;
    char* end = nullptr;
    long val = std::strtol(p, &end, 10);
    if (end == p || errno == ERANGE || val < INT32_MIN || val > INT32_MAX) {
        return false;
    }
    while (*end && std::isspace(static_cast<unsigned char>(*end))) {
        ++end;
    }
    if (*end != '\0') {
        return false;
    }
    *out = static_cast<int32_t>(val);
    return true;
}

}  // namespace oplus_displaycolor
