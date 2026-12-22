<!--
 *******************************************************************************
  Copyright (c) 2026 Accenture

  This program and the accompanying materials are made available under the
  terms of the Apache License Version 2.0 which is available at
  https://www.apache.org/licenses/LICENSE-2.0

  SPDX-License-Identifier: Apache-2.0
 *******************************************************************************
-->

# Traceability Matrix — Eclipse OpenBSW (bootstrap)

**Status:** Bootstrap (first pass). Requirement IDs are study-defined (`SYS-xxx`) and are
referenced from source via Doxygen `\req` / `\trace` tags. No external requirements tool
(DOORS/Polarion) is present in the repository.

## 1. Convention

- Requirement IDs use `SYS-<MODULE>-<NNN>`.
- Source tags: Doxygen `\req SYS-...` in module headers / class docs.
- Test tags: `\trace TEST: <TestSuite> (<path>)`.
- Evidence: focused test name + commit hash + build preset.

## 2. Bootstrapped mappings

| Req ID | Module | Source | Test | Status |
|---|---|---|---|---|
| SYS-ECUMODE-001 | ecumode | `libs/bsw/ecumode/include/ecumode/CommStateManagerPhase5.h` | `EcuModeManagerTest` | Partial |
| SYS-ECUMODE-002 | ecumode | same | `EcuModeManagerTest` | Partial |
| SYS-ECUMODE-003 | ecumode | same | `EcuModeManagerTest` | Partial |
| SYS-ECUMODE-004 | ecumode | same | `wakeup_source_propagates_to_normal_mode`, `multiple_wakeup_sources_are_reported_and_propagate_from_standby`, `wakeup_source_does_not_propagate_from_normal_mode` | Partial |
| SYS-ECUMODE-005 | ecumode | same | `EcuModeManagerTest` (run requests) | Partial |
| SYS-ECUMODE-006 | ecumode | same | `EcuModeManagerTest` | Partial |
| SYS-PERSIST-001 | persistence | `libs/bsw/persistence/include/persistence/FlashWearStore.h` | `FlashWearStoreTest` | Partial |
| SYS-PERSIST-002 | persistence, posix BSP | `libs/bsw/persistence/include/persistence/FlashWearStore.h`, `platforms/posix/bsp/bspFlashDriver/include/flash/PosixFlashDriver.h` | `FlashWearStoreTest.DelegatesToFlashDriverWhenBound`, `PosixFlashDriverTest.BindsToFlashWearStore` | Implemented |
| SYS-UDS-001 | uds | `libs/bsw/uds/include/uds/services/cleardiagnosticinformation/ClearDiagnosticInformation.h` | `ClearDiagnosticInformationTest`, `UdsDemSecurityE2ETest.clear_dtc_invokes_dem_clear_all` | Partial |
| SYS-UDS-002 | uds | `libs/bsw/uds/include/uds/services/readdtcinformation/ReadDTCInformation.h` | `ReadDTCInformationTest`, `UdsDemSecurityE2ETest.read_dtc_invokes_dem_get_dtcs_with_status` | Partial |
| SYS-UDS-003 | uds | `libs/bsw/uds/include/uds/services/controldtcsetting/ControlDTCSetting.h` | `ControlDTCSettingTest`, `UdsDemSecurityE2ETest.control_dtc_setting_invokes_dem_suppression` | Partial |
| SYS-UDS-004 | uds | `libs/bsw/uds/include/uds/services/securityaccess/SecurityAccess.h` | `SecurityAccessTest`, `UdsDemSecurityE2ETest.security_access_seed_key_round_trip` | Partial |
| SYS-UDS-005 | uds, flashtransfer | `libs/bsw/uds/include/uds/services/{requestdownload,transferdata,requesttransferexit}`, `libs/bsw/flashtransfer/include/flashtransfer/FlashTransferSession.h` | `FlashTransferSessionTest`, `RequestDownloadTest`, `TransferDataTest`, `TransferExitTest` | Partial |
| SYS-FAULT-001 | faultmanager | `libs/bsw/faultmanager/include/faultmanager/FaultManager.h` | `FaultManagerTest` | Partial |
| SYS-CRYPTO-001 | csm | `libs/bsw/csm/include/csm/Csm.h` | `CsmAesTest` | Partial |
| SYS-CRYPTO-002 | csm | `libs/bsw/csm/include/csm/Csm.h` | `CsmSha256Test` | Partial |
| SYS-CRYPTO-003 | csm | `libs/bsw/csm/include/csm/Csm.h` | `CsmHmacTest` | Partial |
| SYS-CRYPTO-004 | csm | `libs/bsw/csm/include/csm/Csm.h` | `CsmMacVerifyTest` | Partial |
| SYS-CRYPTO-005 | csm | `libs/bsw/csm/include/csm/Csm.h` | `CsmTest` | Partial |
| SYS-SAFETY-001 | wdgm | `libs/bsw/wdgm` | `WdgMTest` | Partial |
| SYS-SAFETY-002 | wdgm | `libs/bsw/wdgm` | `WdgMTest.AlivePass`, `AliveFailTooFew`, `AliveFailTooMany` | Partial |
| SYS-SAFETY-003 | wdgm | `libs/bsw/wdgm` | `WdgMTest.WindowViolation`, `WindowAllowsTickRollover`, `DeadlineAllowsTickRollover` | Partial |
| SYS-SAFETY-004 | wdgm | `libs/bsw/wdgm` | `WdgMTest.QaMismatch`, `QaPass`, `QaCustomVerifierMismatch`, `QaPassSurvivesSubsequentCycles`, `QaNewChallengeRequiresNewResponse` | Partial |
| SYS-SAFETY-005 | wdgm | `libs/bsw/wdgm` | `WdgMTest` (safe-state callback), `WdgMTest.SafeStateCallbackLatchedUntilRecovery` | Partial |
| SYS-CAN-001 | canstack | `libs/bsw/canstack/include/canstack/CanFrame.h` | `CanFrameTest` | Partial |
| SYS-CAN-003 | canstack | `libs/bsw/canstack/include/canstack/SignalDb.h` | `SignalDbTest` | Partial |
| SYS-CAN-004 | canstack | `libs/bsw/canstack/include/canstack/CanRouter.h` | `CanRouterTest` | Partial |
| SYS-GW-001 | commgateway | `libs/bsw/commgateway/include/commgateway/CommStack.h` | `CommStackTest` | Partial |
| SYS-GW-002 | commgateway | `libs/bsw/commgateway/include/commgateway/SignalGateway.h` | `SignalGatewayTest` | Partial |
| SYS-GW-003 | framegateway | `libs/bsw/framegateway/include/framegateway/FrameGateway.h` | `FrameGatewayTest` | Partial |
| SYS-GW-004 | framegateway | `libs/bsw/framegateway/include/framegateway/TpGateway.h` | `TpGatewayTest` | Partial |
| SYS-GW-005 | framegateway | `libs/bsw/framegateway/include/framegateway/GatewayStack.h` | `GatewayStackTest` | Partial |
| SYS-GW-006 | commgateway | `libs/bsw/commgateway/include/commgateway/CommStateManager.h` | `CommStateManagerTest` | Partial |
| SYS-GW-007 | gwbridge | `libs/bsw/gwbridge/include/gwbridge/RouterBridge.h` | `RouterBridgeTest` | Partial |
| SYS-GW-008 | routing | `libs/bsw/routing/include/routing/Router.h` | `RouterTest` | Partial |
| SYS-COMM-001 | commchannel | `libs/bsw/commchannel/include/commchannel/CommChannelManager.h` | `CommChannelManagerTest` | Partial |
| SYS-COMM-002 | modearbiter | `libs/bsw/modearbiter/include/modearbiter/ModeArbiter.h` | `ModeArbiterTest` | Partial |
| SYS-COMM-003 | nm | `libs/bsw/nm/include/nm/CanNm.h` | `CanNmTest` | Partial |
| SYS-COMM-004 | nm | `libs/bsw/nm/include/nm/GatewayNm.h` | `CanNmTest` | Partial |
| SYS-COMM-005 | linknm | `libs/bsw/linknm/include/linknm/LinkManager.h` | `CanNmTest` (indirect) | Partial |
| SYS-INTEGRITY-001 | integrity | `libs/bsw/integrity/include/integrity/IntegrityGuard.h` | `IntegrityGuardTest` | Partial |
| SYS-MW-001 | dds | `libs/bsw/dds/include/dds/PubSub.h` | `PubSubTest` | Partial |
| SYS-MW-002 | dds | `libs/bsw/dds/include/dds/RtpsCodec.h` | `RtpsCodecTest` | Partial |
| SYS-MW-003 | someip | `libs/bsw/someip/include/someip/Message.h` | `MessageTest` | Partial |
| SYS-MW-004 | someip | `libs/bsw/someip/include/someip/ServiceDiscovery.h` | `ServiceDiscoveryTest` | Partial |
| SYS-MW-005 | memoryprotection | `libs/bsw/memoryprotection/include/memoryprotection/RegionManager.h` | `RegionManagerTest` | Partial |
| SYS-MW-006 | multicore | `libs/bsw/multicore/include/multicore/CoreManager.h` | `CoreManagerTest` | Partial |
| SYS-MW-007 | multicore | `libs/bsw/multicore/include/multicore/CrossCoreQueue.h` | `CrossCoreQueueTest` | Partial |
| SYS-MW-008 | timingprotection | `libs/bsw/timingprotection/include/timingprotection/ExecutionTimeMonitor.h` | `ExecutionTimeMonitorTest` | Partial |
| SYS-MW-009 | pfm | `libs/bsw/pfm/include/pfm/ProgramFlowMonitor.h` | `ProgramFlowMonitorTest` | Partial |
| SYS-MW-010 | fmeda | `libs/bsw/fmeda/include/fmeda/FmedaEngine.h` | `FmedaEngineTest` | Partial |
| SYS-MW-011 | obd2 | `libs/bsw/obd2/include/obd2/Odb2ServiceHandler.h` | `Odb2ServiceHandlerTest` | Partial |
| SYS-MW-012 | wwhobd | `libs/bsw/wwhobd/include/wwhobd/WwhObdServiceHandler.h` | `WwhObdServiceHandlerTest` | Partial |
| SYS-MW-013 | secureboot | `libs/bsw/secureboot/include/secureboot/SecureBootVerifier.h` | `SecureBootVerifierTest` | Partial |
| SYS-MW-014 | asil | `libs/bsw/asil/include/asil/Asil.h` | `AsilTest` | Partial |
| SYS-SEC-001 | securedpdu | `libs/bsw/securedpdu/include/securedpdu/SecuredPduHandler.h` | `SecuredPduTest` | Partial |
| SYS-SEC-002 | securedpdu | same | `SecuredPduTest` | Partial |

## 3. Next steps (N1.4)

1. Keep tags and matrix rows in sync; add remaining module/service mappings (e.g. additional UDS services, persistence blocks).
2. Add per-test `\req` references where suites map 1:1.
3. Generate matrix automatically (script) once tags are in place.
4. Keep this document in sync with `MIDDLEWARE_STACK_STUDY_PLAN.md` / `NEXT_ACTIVITY_PLAN.md`.

## 4. Verification

- Traceability bootstrap: requirement tags added to delivered module headers; matrix expanded to cover gateway, CAN stack, NM/ComM, integrity, DDS/SOME/IP, multicore, memory/timing protection and safety modules.
- Focused tests: `ecumode` + `persistence` unit tests (POSIX) — not run locally (no toolchain); WdgM unit tests were compiled and run with Zig 0.17.1 (12/12 passed).
- Evidence: commit hash + test logs to be archived in CI.