// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "device_settings.h"
enum class EnrollmentResult { Waiting, Changed, Denied, Retry, ClockMissing, TrustError };
EnrollmentResult runDeviceEnrollment(kielio::DeviceSettings &settings);
