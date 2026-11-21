// Android-15 compatible android::base::LogMessage, self-contained.
//
// Why this file exists
// --------------------
// The shipped ORMS service logs through android::base::LogMessage from
// libbase.so. The only libbase headers on this host are the api36 ones, and
// those carry the *Android 16* libbase API (an unscoped
// `enum LogSeverity { VERBOSE=0, ... }` and a std::function-based logger)
// which does not match this ROM's Android 15 libbase.so at all - different
// enumerator values, different constructor set, different class layout.
//
// But LogMessage's severity is a plain integer on the wire, so the whole class
// can be reimplemented on top of liblog's stable C API and produce byte-for-
// byte identical log output, with no libbase dependency at all.
//
// Severity mapping is Android 15 libbase's logPriority():
//   2=VERBOSE 3=DEBUG 4=INFO 5=WARN 6=ERROR 7=FATAL 8=NONE
// A value outside that set is dropped, exactly as libbase does.
//
// Confirmed on the device (2026-10-27): the shipped binary's severity-3
// lines reach logcat as __android_log_print(3, ...) = ANDROID_LOG_DEBUG, and
// its severity-5 line appears as "W ORMS_AIDL_HAL: ...".
#pragma once

#include <android/log.h>

#include <ostream>
#include <sstream>
#include <string>

namespace android {
namespace base {

enum LogSeverity {
  kVerbose = 2,
  kDebug = 3,
  kInfo = 4,
  kWarn = 5,
  kError = 6,
  kFatal = 7,
  kNone = 8,
};

// The unscoped spellings libbase also carries. They name the same values.
// These live INSIDE namespace android::base, which is where API 35's
// android/base/logging.h puts them; the sources spell them
// android::base::FATAL. Defining them at global scope instead breaks every
// qualified use of the name, so keep them here.
constexpr LogSeverity VERBOSE = kVerbose;
constexpr LogSeverity DEBUG = kDebug;
constexpr LogSeverity INFO = kInfo;
constexpr LogSeverity WARNING = kWarn;
constexpr LogSeverity ERROR = kError;
constexpr LogSeverity FATAL = kFatal;

// Upstream libbase also exposes a constructor that takes the log function to
// use; a null one means "use the default logger", which is what the Android
// 15 sources pass.
using LogFunction = void (*)(const char* file, unsigned int line, LogSeverity severity,
                             const char* tag, int);

class LogMessage {
 public:
  LogMessage(const char* file, unsigned int line, LogSeverity severity, const char* tag)
      : severity_(severity), tag_(tag) {}

  LogMessage(const char* file, unsigned int line, LogSeverity severity, const char* tag,
             LogFunction /* log_function */)
      : severity_(severity), tag_(tag) {}

  // The api 36 spelling: a trailing cookie instead of a log function.
  LogMessage(const char* file, unsigned int line, LogSeverity severity, const char* tag,
             int /* cookie */)
      : severity_(severity), tag_(tag) {}

  ~LogMessage() {
    const int prio = priority(severity_);
    if (prio < 0) return;
    const std::string msg = stream_.str();
    if (msg.empty()) return;
    __android_log_print(prio, tag_, "%s", msg.c_str());
  }

  std::ostream& stream() { return stream_; }

 private:
  static int priority(LogSeverity severity) {
    switch (severity) {
      case kVerbose: return ANDROID_LOG_VERBOSE;
      case kDebug: return ANDROID_LOG_DEBUG;
      case kInfo: return ANDROID_LOG_INFO;
      case kWarn: return ANDROID_LOG_WARN;
      case kError: return ANDROID_LOG_ERROR;
      case kFatal: return ANDROID_LOG_FATAL;
      case kNone: return -1;
    }
    return -1;
  }

  LogSeverity severity_;
  const char* tag_;
  std::ostringstream stream_;
};

}  // namespace base
}  // namespace android
