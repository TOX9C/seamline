/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/Displays.h"

namespace deskflow {

// Called from the input thread. An empty source dismisses the hint.
void showDisplayDrag(DisplayRect source = {}, DisplayRect destination = {}, bool right = false);

} // namespace deskflow
