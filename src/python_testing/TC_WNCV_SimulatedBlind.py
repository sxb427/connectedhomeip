#
#    Copyright (c) 2026 Project CHIP Authors
#    All rights reserved.
#
#    Licensed under the Apache License, Version 2.0 (the "License");
#    you may not use this file except in compliance with the License.
#    You may obtain a copy of the License at
#
#        http://www.apache.org/licenses/LICENSE-2.0
#
#    Unless required by applicable law or agreed to in writing, software
#    distributed under the License is distributed on an "AS IS" BASIS,
#    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
#    See the License for the specific language governing permissions and
#    limitations under the License.

# === BEGIN CI TEST ARGUMENTS ===
# test-runner-runs:
#   run1:
#     app: ${ALL_DEVICES_APP}
#     app-args: --device window-covering:1 --discriminator 1234 --KVS kvs1
#     script-args: >
#       --storage-path admin_storage.json
#       --commissioning-method on-network
#       --discriminator 1234
#       --passcode 20202021
#       --endpoint 1
#     factory-reset: true
#     quiet: true
#   run2:
#     app: ${ALL_DEVICES_APP}
#     app-args: --device window-covering-roller-shade:1 --discriminator 1234 --KVS kvs2
#     script-args: >
#       --storage-path admin_storage.json
#       --commissioning-method on-network
#       --discriminator 1234
#       --passcode 20202021
#       --endpoint 1
#     factory-reset: true
#     quiet: true
# === END CI TEST ARGUMENTS ===

import asyncio
import logging
import time

from mobly import asserts

import matter.clusters as Clusters
from matter.clusters.Types import NullValue
from matter.interaction_model import InteractionModelError, Status
from matter.testing.decorators import async_test_body
from matter.testing.event_attribute_reporting import AttributeSubscriptionHandler
from matter.testing.matter_testing import MatterTestCommissionedDevice
from matter.testing.runner import default_matter_test_main

log = logging.getLogger(__name__)

WNCV = Clusters.WindowCovering
ATTRS = WNCV.Attributes
CMDS = WNCV.Commands


class TC_WNCV_SimulatedBlind(MatterTestCommissionedDevice):
    """End-to-end verification of calibrated simulated Window Covering attributes and IM subscription reports."""

    async def _wait_for_condition(self, predicate, timeout_sec: float, description: str, poll_sec: float = 0.05):
        deadline = time.monotonic() + timeout_sec
        while time.monotonic() < deadline:
            if predicate():
                return
            await asyncio.sleep(poll_sec)
        asserts.fail(f"Timed out after {timeout_sec:.1f}s waiting for: {description}")

    @staticmethod
    def _reported_values(sub: AttributeSubscriptionHandler, attr) -> list:
        with sub._lock:
            return [entry.value for entry in sub._attribute_reports.get(attr, [])]

    @async_test_body
    async def test_TC_WNCV_SimulatedBlind(self):
        endpoint = self.get_endpoint()

        # 1. Verify initial calibrated state via reads
        feature_map = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.FeatureMap)
        has_lift = bool(feature_map & WNCV.Bitmaps.Feature.kLift)
        has_pa_lift = bool(feature_map & WNCV.Bitmaps.Feature.kPositionAwareLift)
        has_tilt = bool(feature_map & WNCV.Bitmaps.Feature.kTilt)
        has_pa_tilt = bool(feature_map & WNCV.Bitmaps.Feature.kPositionAwareTilt)
        log.info("FeatureMap=0x%02x (LF=%s PA_LF=%s TL=%s PA_TL=%s)",
                 feature_map, has_lift, has_pa_lift, has_tilt, has_pa_tilt)
        asserts.assert_true(has_lift and has_pa_lift, "Expected Lift + PositionAwareLift features")

        config_status = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.ConfigStatus)
        asserts.assert_true(bool(config_status & WNCV.Bitmaps.ConfigStatus.kOperational),
                            f"Expected ConfigStatus.Operational set, got 0x{config_status:02x}")
        asserts.assert_true(bool(config_status & WNCV.Bitmaps.ConfigStatus.kLiftPositionAware),
                            f"Expected ConfigStatus.LiftPositionAware set, got 0x{config_status:02x}")
        if has_pa_tilt:
            asserts.assert_true(bool(config_status & WNCV.Bitmaps.ConfigStatus.kTiltPositionAware),
                                f"Expected ConfigStatus.TiltPositionAware set, got 0x{config_status:02x}")

        op_status = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.OperationalStatus)
        asserts.assert_equal(op_status, 0, "Expected initial OperationalStatus == 0 (Stall)")

        cur_lift = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionLiftPercent100ths)
        tgt_lift = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.TargetPositionLiftPercent100ths)
        cur_lift_pct = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionLiftPercentage)
        act_lift = await self.read_single_attribute_check_success(
            endpoint=endpoint, cluster=WNCV, attribute=ATTRS.NumberOfActuationsLift)
        asserts.assert_equal(cur_lift, 0, "Expected calibrated CurrentPositionLiftPercent100ths == 0")
        asserts.assert_equal(tgt_lift, 0, "Expected calibrated TargetPositionLiftPercent100ths == 0 (non-null)")
        asserts.assert_equal(cur_lift_pct, 0, "Expected CurrentPositionLiftPercentage == 0")
        asserts.assert_equal(act_lift, 0, "Expected initial NumberOfActuationsLift == 0")

        if has_pa_tilt:
            cur_tilt = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionTiltPercent100ths)
            tgt_tilt = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.TargetPositionTiltPercent100ths)
            act_tilt = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.NumberOfActuationsTilt)
            asserts.assert_equal(cur_tilt, 0, "Expected calibrated CurrentPositionTiltPercent100ths == 0")
            asserts.assert_equal(tgt_tilt, 0, "Expected calibrated TargetPositionTiltPercent100ths == 0 (non-null)")
            asserts.assert_equal(act_tilt, 0, "Expected initial NumberOfActuationsTilt == 0")

        # 2. Establish live cluster-level IM subscription
        sub = AttributeSubscriptionHandler(expected_cluster=WNCV)
        await sub.start(self.default_controller, self.dut_node_id, endpoint=endpoint,
                        min_interval_sec=0, max_interval_sec=10, keepSubscriptions=True)
        try:
            # 3. DownOrClose: verify gradual motion + all subscription reports
            sub.reset()
            await self.send_single_cmd(cmd=CMDS.DownOrClose(), endpoint=endpoint)

            await self._wait_for_condition(
                lambda: (
                    10000 in self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths)
                    and 0 in self._reported_values(sub, ATTRS.OperationalStatus)
                    and (not has_pa_tilt or 10000 in self._reported_values(sub, ATTRS.CurrentPositionTiltPercent100ths))
                ),
                timeout_sec=6.0,
                description="DownOrClose completion reports",
            )

            tgt_reports = self._reported_values(sub, ATTRS.TargetPositionLiftPercent100ths)
            cur_reports = self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths)
            pct_reports = self._reported_values(sub, ATTRS.CurrentPositionLiftPercentage)
            op_reports = self._reported_values(sub, ATTRS.OperationalStatus)
            act_reports = self._reported_values(sub, ATTRS.NumberOfActuationsLift)
            log.info("DownOrClose reports: target=%s cur_count=%d cur_last=%s pct_last=%s op=%s act=%s",
                     tgt_reports, len(cur_reports), cur_reports[-1], pct_reports[-1] if pct_reports else None,
                     op_reports, act_reports)

            asserts.assert_in(10000, tgt_reports, "Expected TargetPositionLiftPercent100ths=10000 report")
            asserts.assert_true(any(0 < v < 10000 for v in cur_reports),
                                f"Expected intermediate lift position reports during travel, got {cur_reports}")
            asserts.assert_equal(cur_reports[-1], 10000, "Expected final lift report == 10000")
            asserts.assert_equal(pct_reports[-1], 100, "Expected final CurrentPositionLiftPercentage report == 100")
            asserts.assert_true(any((v & 0x0C) == 0x08 for v in op_reports),
                                f"Expected OperationalStatus Closing lift bits (0x08) report, got {op_reports}")
            asserts.assert_equal(op_reports[-1], 0, f"Expected final OperationalStatus report == 0, got {op_reports}")
            asserts.assert_in(1, act_reports, f"Expected NumberOfActuationsLift=1 report, got {act_reports}")

            if has_pa_tilt:
                tilt_cur_reports = self._reported_values(sub, ATTRS.CurrentPositionTiltPercent100ths)
                tilt_pct_reports = self._reported_values(sub, ATTRS.CurrentPositionTiltPercentage)
                tilt_act_reports = self._reported_values(sub, ATTRS.NumberOfActuationsTilt)
                asserts.assert_true(any(0 < v < 10000 for v in tilt_cur_reports),
                                    f"Expected intermediate tilt reports, got {tilt_cur_reports}")
                asserts.assert_equal(tilt_cur_reports[-1], 10000)
                asserts.assert_equal(tilt_pct_reports[-1], 100)
                asserts.assert_in(1, tilt_act_reports)

            # 4. GoToLiftPercentage(3500): verify Opening motion + report accuracy + Lift-only isolation
            sub.reset()
            await self.send_single_cmd(cmd=CMDS.GoToLiftPercentage(liftPercent100thsValue=3500), endpoint=endpoint)
            await self._wait_for_condition(
                lambda: (
                    3500 in self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths)
                    and 0 in self._reported_values(sub, ATTRS.OperationalStatus)
                ),
                timeout_sec=6.0,
                description="GoToLiftPercentage(3500) completion reports",
            )

            cur_reports = self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths)
            pct_reports = self._reported_values(sub, ATTRS.CurrentPositionLiftPercentage)
            op_reports = self._reported_values(sub, ATTRS.OperationalStatus)
            act_reports = self._reported_values(sub, ATTRS.NumberOfActuationsLift)
            asserts.assert_in(3500, self._reported_values(sub, ATTRS.TargetPositionLiftPercent100ths))
            asserts.assert_true(any(3500 < v < 10000 for v in cur_reports),
                                f"Expected intermediate opening reports, got {cur_reports}")
            asserts.assert_equal(cur_reports[-1], 3500)
            asserts.assert_equal(pct_reports[-1], 35)
            asserts.assert_true(any((v & 0x0C) == 0x04 for v in op_reports),
                                f"Expected OperationalStatus Opening lift bits (0x04) report, got {op_reports}")
            asserts.assert_equal(op_reports[-1], 0)
            asserts.assert_in(2, act_reports, f"Expected NumberOfActuationsLift=2 report, got {act_reports}")

            # Verify direct reads match reported state
            asserts.assert_equal(
                await self.read_single_attribute_check_success(
                    endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionLiftPercent100ths),
                3500)
            if has_pa_tilt:
                asserts.assert_equal(
                    await self.read_single_attribute_check_success(
                        endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionTiltPercent100ths),
                    10000, "Lift-only command must not disturb Tilt")

                # 5. GoToTiltPercentage(7250): independent Tilt control + reports
                sub.reset()
                await self.send_single_cmd(cmd=CMDS.GoToTiltPercentage(tiltPercent100thsValue=7250), endpoint=endpoint)
                await self._wait_for_condition(
                    lambda: (
                        7250 in self._reported_values(sub, ATTRS.CurrentPositionTiltPercent100ths)
                        and 0 in self._reported_values(sub, ATTRS.OperationalStatus)
                    ),
                    timeout_sec=6.0,
                    description="GoToTiltPercentage(7250) completion reports",
                )
                tilt_cur = self._reported_values(sub, ATTRS.CurrentPositionTiltPercent100ths)
                tilt_pct = self._reported_values(sub, ATTRS.CurrentPositionTiltPercentage)
                tilt_op = self._reported_values(sub, ATTRS.OperationalStatus)
                tilt_act = self._reported_values(sub, ATTRS.NumberOfActuationsTilt)
                asserts.assert_equal(tilt_cur[-1], 7250)
                asserts.assert_equal(tilt_pct[-1], 72)
                asserts.assert_true(any((v & 0x30) == 0x10 for v in tilt_op),
                                    f"Expected OperationalStatus Opening tilt bits (0x10) report, got {tilt_op}")
                asserts.assert_equal(tilt_op[-1], 0)
                asserts.assert_in(2, tilt_act)
                asserts.assert_equal(
                    await self.read_single_attribute_check_success(
                        endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionLiftPercent100ths),
                    3500, "Tilt-only command must not disturb Lift")

            # 6. Mid-flight StopMotion: start closing to 10000, stop mid-travel, verify freeze + reports
            sub.reset()
            await self.send_single_cmd(cmd=CMDS.GoToLiftPercentage(liftPercent100thsValue=10000), endpoint=endpoint)
            await asyncio.sleep(0.45)
            await self.send_single_cmd(cmd=CMDS.StopMotion(), endpoint=endpoint)

            await self._wait_for_condition(
                lambda: 0 in self._reported_values(sub, ATTRS.OperationalStatus),
                timeout_sec=2.0,
                description="StopMotion OperationalStatus==0 report",
            )
            await asyncio.sleep(0.4)
            stopped_cur = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.CurrentPositionLiftPercent100ths)
            stopped_tgt = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.TargetPositionLiftPercent100ths)
            stopped_op = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.OperationalStatus)
            log.info("After StopMotion: cur=%d tgt=%d op=0x%02x", stopped_cur, stopped_tgt, stopped_op)
            asserts.assert_true(3500 < stopped_cur < 10000,
                                f"Expected mid-travel halt between 3500 and 10000, got {stopped_cur}")
            asserts.assert_equal(stopped_tgt, stopped_cur, "StopMotion must snap Target == Current")
            asserts.assert_equal(stopped_op, 0, "StopMotion must clear OperationalStatus to 0")
            asserts.assert_equal(self._reported_values(sub, ATTRS.TargetPositionLiftPercent100ths)[-1], stopped_cur,
                                 "Expected TargetPositionLiftPercent100ths snap report after StopMotion")

            # Confirm no position drift after StopMotion
            count_before = len(self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths))
            await asyncio.sleep(0.4)
            count_after = len(self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths))
            asserts.assert_equal(count_after, count_before, "Unexpected position reports after StopMotion")

            # 7. Mode transitions & ConfigStatus/Position reports
            # 7a. MotorDirectionReversed
            sub.reset()
            res = await self.default_controller.WriteAttribute(
                self.dut_node_id, [(endpoint, ATTRS.Mode(WNCV.Bitmaps.Mode.kMotorDirectionReversed))])
            asserts.assert_equal(res[0].Status, Status.Success)
            await self._wait_for_condition(
                lambda: any(bool(v & WNCV.Bitmaps.ConfigStatus.kLiftMovementReversed)
                            for v in self._reported_values(sub, ATTRS.ConfigStatus)),
                timeout_sec=2.0,
                description="ConfigStatus.LiftMovementReversed report",
            )
            res = await self.default_controller.WriteAttribute(self.dut_node_id, [(endpoint, ATTRS.Mode(0))])
            asserts.assert_equal(res[0].Status, Status.Success)

            # 7b. MaintenanceMode -> BUSY
            sub.reset()
            res = await self.default_controller.WriteAttribute(
                self.dut_node_id, [(endpoint, ATTRS.Mode(WNCV.Bitmaps.Mode.kMaintenanceMode))])
            asserts.assert_equal(res[0].Status, Status.Success)
            await self._wait_for_condition(
                lambda: any(not bool(v & WNCV.Bitmaps.ConfigStatus.kOperational)
                            for v in self._reported_values(sub, ATTRS.ConfigStatus)),
                timeout_sec=2.0,
                description="ConfigStatus.Operational cleared report in MaintenanceMode",
            )
            try:
                await self.send_single_cmd(cmd=CMDS.UpOrOpen(), endpoint=endpoint)
                asserts.fail("Expected UpOrOpen to fail with BUSY during MaintenanceMode")
            except InteractionModelError as e:
                asserts.assert_equal(e.status, Status.Busy)

            res = await self.default_controller.WriteAttribute(self.dut_node_id, [(endpoint, ATTRS.Mode(0))])
            asserts.assert_equal(res[0].Status, Status.Success)
            await self._wait_for_condition(
                lambda: bool(self._reported_values(sub, ATTRS.ConfigStatus)[-1] & WNCV.Bitmaps.ConfigStatus.kOperational)
                if self._reported_values(sub, ATTRS.ConfigStatus) else False,
                timeout_sec=2.0,
                description="ConfigStatus.Operational restored report",
            )

            # 7c. CalibrationMode -> nulls positions, rejects motion with FAILURE, auto-resolves to 0
            sub.reset()
            res = await self.default_controller.WriteAttribute(
                self.dut_node_id, [(endpoint, ATTRS.Mode(WNCV.Bitmaps.Mode.kCalibrationMode))])
            asserts.assert_equal(res[0].Status, Status.Success)
            await self._wait_for_condition(
                lambda: NullValue in self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths),
                timeout_sec=2.0,
                description="CurrentPositionLiftPercent100ths Null report on CalibrationMode entry",
            )
            try:
                await self.send_single_cmd(cmd=CMDS.DownOrClose(), endpoint=endpoint)
                asserts.fail("Expected DownOrClose to fail with FAILURE during CalibrationMode")
            except InteractionModelError as e:
                asserts.assert_equal(e.status, Status.Failure)

            # Wait for 3s simulated calibration routine to complete and report calibrated 0
            await self._wait_for_condition(
                lambda: (
                    0 in self._reported_values(sub, ATTRS.CurrentPositionLiftPercent100ths)
                    and 0 in self._reported_values(sub, ATTRS.TargetPositionLiftPercent100ths)
                    and 0 in self._reported_values(sub, ATTRS.Mode)
                ),
                timeout_sec=5.0,
                description="Calibration completion reports (Current=0, Target=0, Mode=0)",
            )
            final_cfg = await self.read_single_attribute_check_success(
                endpoint=endpoint, cluster=WNCV, attribute=ATTRS.ConfigStatus)
            asserts.assert_true(bool(final_cfg & WNCV.Bitmaps.ConfigStatus.kOperational),
                                "Expected device operational after calibration completes")
        finally:
            sub.cancel()


if __name__ == "__main__":
    default_matter_test_main()
