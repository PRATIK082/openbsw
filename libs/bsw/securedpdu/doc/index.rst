..
   *******************************************************************************
   Copyright (c) 2026 Accenture

   This program and the accompanying materials are made available under the
   terms of the Apache License Version 2.0 which is available at
   https://www.apache.org/licenses/LICENSE-2.0

   SPDX-License-Identifier: Apache-2.0
   *******************************************************************************

securedpdu
==========

Authenticated PDU protection with freshness counters and replay protection.

Wire format::

    payload | freshness counter (4 bytes, big endian) | truncated MAC (N bytes)

``SecuredPduHandler`` builds and verifies secured PDUs using a per-PDU HMAC key
from :doc:`keym <../../keym/include/keym/KeyM>` and
:doc:`csm <../../csm/include/csm/Csm>` for the HMAC-SHA256 computation. The
truncated authenticator length (default 8 bytes) and the replay window are
configured per PDU in ``SecuredPduConfig``.

``FreshnessManager`` keeps one monotonic transmit counter and one replay
window per PDU. State is persisted through ``IFreshnessStorage``:
``InMemoryFreshnessStorage`` for tests/simulation and
``PersistenceFreshnessStorage`` for NvM-backed deployments. Transmit counters
never wrap; once exhausted the PDU must be re-initialized.

``SecuredFrameHandler`` is a thin adapter so ``framegateway`` callbacks can
secure outgoing and verify incoming PDUs without changing framegateway
internals.
