#pragma once
#include "device_settings.h"
enum class EnrollmentResult { Waiting, Changed, Denied, Retry, ClockMissing, TrustError };
EnrollmentResult runDeviceEnrollment(kielio::DeviceSettings &settings);
