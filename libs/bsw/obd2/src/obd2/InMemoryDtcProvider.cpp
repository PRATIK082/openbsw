/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <obd2/InMemoryDtcProvider.h>

namespace obd2
{

void InMemoryDtcProvider::clear()
{
    _storedDtcs.clear();
    _pendingDtcs.clear();
}

} // namespace obd2
