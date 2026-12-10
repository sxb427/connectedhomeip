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

#pragma once

#include <optional>

#include <app/ConcreteAttributePath.h>
#include <app/clusters/window-covering-server/WindowCoveringCluster.h>
#include <app/util/basic-types.h>
#include <device/types/window-covering/WindowCovering.h>
#include <lib/core/CHIPError.h>
#include <lib/core/TLV.h>
#include <lib/support/Span.h>
#include <oob-accessors/OOBAccessor.h>

namespace chip::app {

class WindowCoveringAccessor : public OOBAccessor
{
public:
    WindowCoveringAccessor(Clusters::WindowCovering::WindowCoveringCluster & cluster, EndpointId endpointId) :
        mCluster(cluster), mEndpointId(endpointId)
    {}

    explicit WindowCoveringAccessor(WindowCovering & device) :
        WindowCoveringAccessor(device.WindowCoveringCluster(), device.GetEndpointId())
    {}

    ~WindowCoveringAccessor() override = default;

    std::optional<CHIP_ERROR> HandleAction(CharSpan actionName, ByteSpan tlvBuffer) override;

private:
    std::optional<CHIP_ERROR> SetAttribute(const ConcreteDataAttributePath & path, TLV::TLVReader & reader);

    Clusters::WindowCovering::WindowCoveringCluster & mCluster;
    EndpointId mEndpointId;
};

} // namespace chip::app
