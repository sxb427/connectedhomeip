/*
 *    Copyright (c) 2026 Project CHIP Authors
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 */

#include <device/types/window-covering/WindowCoveringAccessor.h>

#include <app/data-model/Decode.h>
#include <app/data-model/Nullable.h>
#include <lib/support/CodeUtils.h>
#include <lib/support/logging/CHIPLogging.h>
#include <oob-accessors/OOBDataSerializer.h>

using namespace chip::app::Clusters;

namespace chip::app {

namespace {

constexpr uint16_t kMaxSafetyStatusMask = 0x0FFF;

} // namespace

std::optional<CHIP_ERROR> WindowCoveringAccessor::HandleAction(CharSpan actionName, ByteSpan tlvBuffer)
{
    if (!actionName.data_equal(OOBDataSerializer::kSetAttributeAction))
    {
        return std::nullopt;
    }

    auto parseResult = OOBDataSerializer::ParseAttributeRequest(tlvBuffer);
    if (std::holds_alternative<CHIP_ERROR>(parseResult))
    {
        CHIP_ERROR err = std::get<CHIP_ERROR>(parseResult);
        ChipLogError(Support, "Failed to parse attribute request: %" CHIP_ERROR_FORMAT, err.Format());
        return err;
    }

    auto & request = std::get<OOBDataSerializer::AttributeRequest>(parseResult);
    if (request.path.mEndpointId != mEndpointId)
    {
        return std::nullopt;
    }

    return SetAttribute(request.path, request.value);
}

std::optional<CHIP_ERROR> WindowCoveringAccessor::SetAttribute(const ConcreteDataAttributePath & path, TLV::TLVReader & reader)
{
    if (path.mClusterId != Clusters::WindowCovering::Id)
    {
        return std::nullopt;
    }

    using namespace Clusters::WindowCovering;

    switch (path.mAttributeId)
    {
    case Attributes::CurrentPositionLiftPercent100ths::Id: {
        VerifyOrReturnError(mCluster.GetFeatureMap().Has(Feature::kPositionAwareLift),
                            CHIP_IM_GLOBAL_STATUS(UnsupportedAttribute));
        NPercent100ths value;
        ReturnErrorOnFailure(DataModel::Decode(reader, value));
        VerifyOrReturnError(value.IsNull() || value.Value() <= kWcPercent100thsMaxClosed, CHIP_IM_GLOBAL_STATUS(ConstraintError));
        mCluster.SetCurrentPositionLiftPercent100ths(value);
        return CHIP_NO_ERROR;
    }
    case Attributes::TargetPositionLiftPercent100ths::Id: {
        VerifyOrReturnError(mCluster.GetFeatureMap().Has(Feature::kPositionAwareLift),
                            CHIP_IM_GLOBAL_STATUS(UnsupportedAttribute));
        NPercent100ths value;
        ReturnErrorOnFailure(DataModel::Decode(reader, value));
        VerifyOrReturnError(value.IsNull() || value.Value() <= kWcPercent100thsMaxClosed, CHIP_IM_GLOBAL_STATUS(ConstraintError));
        mCluster.SetTargetPositionLiftPercent100ths(value);
        return CHIP_NO_ERROR;
    }
    case Attributes::CurrentPositionTiltPercent100ths::Id: {
        VerifyOrReturnError(mCluster.GetFeatureMap().Has(Feature::kPositionAwareTilt),
                            CHIP_IM_GLOBAL_STATUS(UnsupportedAttribute));
        NPercent100ths value;
        ReturnErrorOnFailure(DataModel::Decode(reader, value));
        VerifyOrReturnError(value.IsNull() || value.Value() <= kWcPercent100thsMaxClosed, CHIP_IM_GLOBAL_STATUS(ConstraintError));
        mCluster.SetCurrentPositionTiltPercent100ths(value);
        return CHIP_NO_ERROR;
    }
    case Attributes::TargetPositionTiltPercent100ths::Id: {
        VerifyOrReturnError(mCluster.GetFeatureMap().Has(Feature::kPositionAwareTilt),
                            CHIP_IM_GLOBAL_STATUS(UnsupportedAttribute));
        NPercent100ths value;
        ReturnErrorOnFailure(DataModel::Decode(reader, value));
        VerifyOrReturnError(value.IsNull() || value.Value() <= kWcPercent100thsMaxClosed, CHIP_IM_GLOBAL_STATUS(ConstraintError));
        mCluster.SetTargetPositionTiltPercent100ths(value);
        return CHIP_NO_ERROR;
    }
    case Attributes::SafetyStatus::Id: {
        uint16_t rawStatus = 0;
        ReturnErrorOnFailure(DataModel::Decode(reader, rawStatus));
        VerifyOrReturnError(rawStatus <= kMaxSafetyStatusMask, CHIP_IM_GLOBAL_STATUS(ConstraintError));
        mCluster.SetSafetyStatus(BitMask<SafetyStatus>(rawStatus));
        return CHIP_NO_ERROR;
    }
    default:
        return std::nullopt;
    }
}

} // namespace chip::app
