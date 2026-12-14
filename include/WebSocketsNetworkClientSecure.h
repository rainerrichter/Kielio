// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "KielioSecureClient.h"

// NETWORK_CUSTOM: replace the library's declaration-only example header with
// project-owned concrete clients. The pre-build script puts this include first.
using WebSocketsNetworkClient = NetworkClient;
using WebSocketsNetworkClientSecure = KielioSecureClient;
