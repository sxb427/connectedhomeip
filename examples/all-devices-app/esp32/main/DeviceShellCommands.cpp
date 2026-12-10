/*
 *
 *    Copyright (c) 2025-2026 Project CHIP Authors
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

#include "DeviceShellCommands.h"
#include "DeviceTypeSelection.h"
#include <cstdlib>
#include <cstring>
#include <device-factory/DeviceFactory.h>
#include <lib/shell/streamer.h>

#if ALL_DEVICES_ENABLE_WINDOW_COVERING
#include <device/types/window-covering/impl/SimulatedWindowCovering.h>
#endif

namespace chip {
namespace Shell {

#if ALL_DEVICES_ENABLE_WINDOW_COVERING
namespace {

// Note: On ESP32, Matter Shell commands are already dispatched via PlatformMgr().ScheduleWork()
// on the CHIP thread with the CHIP stack locked.
CHIP_ERROR WindowCoveringShellHandler(int argc, char ** argv)
{
    if (argc < 1)
    {
        streamer_printf(streamer_get(), "Usage: matter wncv <status|open|close|stop|lift <0..10000>|tilt <0..10000>>\r\n");
        return CHIP_ERROR_INVALID_ARGUMENT;
    }

    auto * dev = GetActiveWindowCovering();
    if (dev == nullptr)
    {
        streamer_printf(streamer_get(), "No active window-covering device\r\n");
        return CHIP_ERROR_INCORRECT_STATE;
    }

    CHIP_ERROR err = CHIP_NO_ERROR;
    if (strcmp(argv[0], "status") == 0)
    {
        auto & c  = dev->WindowCoveringCluster();
        auto curL = c.GetCurrentPositionLiftPercent100ths();
        auto tgtL = c.GetTargetPositionLiftPercent100ths();
        auto curT = c.GetCurrentPositionTiltPercent100ths();
        auto tgtT = c.GetTargetPositionTiltPercent100ths();
        streamer_printf(streamer_get(), "Lift=%d/%d Tilt=%d/%d Op=0x%02X Cfg=0x%02X Mode=0x%02X ActL=%u ActT=%u\r\n",
                        curL.IsNull() ? -1 : static_cast<int>(curL.Value()), tgtL.IsNull() ? -1 : static_cast<int>(tgtL.Value()),
                        curT.IsNull() ? -1 : static_cast<int>(curT.Value()), tgtT.IsNull() ? -1 : static_cast<int>(tgtT.Value()),
                        c.GetOperationalStatus().Raw(), c.GetConfigStatus().Raw(), c.GetMode().Raw(),
                        c.GetNumberOfActuationsLift(), c.GetNumberOfActuationsTilt());
    }
    else if (strcmp(argv[0], "open") == 0)
    {
        err = dev->Open();
    }
    else if (strcmp(argv[0], "close") == 0)
    {
        err = dev->Close();
    }
    else if (strcmp(argv[0], "stop") == 0)
    {
        err = dev->Stop();
    }
    else if (strcmp(argv[0], "lift") == 0 && argc == 2)
    {
        unsigned long val = strtoul(argv[1], nullptr, 10);
        err               = (val <= 10000) ? dev->MoveLiftTo(static_cast<Percent100ths>(val)) : CHIP_ERROR_INVALID_ARGUMENT;
    }
    else if (strcmp(argv[0], "tilt") == 0 && argc == 2)
    {
        unsigned long val = strtoul(argv[1], nullptr, 10);
        err               = (val <= 10000) ? dev->MoveTiltTo(static_cast<Percent100ths>(val)) : CHIP_ERROR_INVALID_ARGUMENT;
    }
    else
    {
        err = CHIP_ERROR_INVALID_ARGUMENT;
        streamer_printf(streamer_get(), "Usage: matter wncv <status|open|close|stop|lift <0..10000>|tilt <0..10000>>\r\n");
    }

    return err;
}

} // namespace
#endif // ALL_DEVICES_ENABLE_WINDOW_COVERING

Shell::Engine DeviceCommands::sSubShell;

void DeviceCommands::Register()
{
    static const shell_command_t subCommands[] = {
        { &SetDeviceTypeHandler, "set", "Usage: devtype set <device-type>" },
    };
    sSubShell.RegisterCommands(subCommands, MATTER_ARRAY_SIZE(subCommands));

    // Register the root `devtype` command in the top-level shell.
    static const shell_command_t devtypeCommand = { &DeviceHandler, "devtype", "Device type management commands" };

    Engine::Root().RegisterCommands(&devtypeCommand, 1);

#if ALL_DEVICES_ENABLE_WINDOW_COVERING
    static const shell_command_t wncvCommand = { &WindowCoveringShellHandler, "wncv",
                                                 "Local window covering control (status|open|close|stop|lift|tilt)" };
    Engine::Root().RegisterCommands(&wncvCommand, 1);
#endif
}

CHIP_ERROR DeviceCommands::SetDeviceTypeHandler(int argc, char ** argv)
{
    if (argc != 1)
    {
        const auto supportedDeviceTypes = chip::app::NoHooksDeviceFactory::GetInstance().SupportedDeviceTypes();
        streamer_printf(streamer_get(), "Usage: devtype set <device-type>\r\n");
        streamer_printf(streamer_get(), "Example: devtype set contact-sensor\r\n");
        streamer_printf(streamer_get(), "Example: devtype set * (all bridged devices)\r\n");
        streamer_printf(streamer_get(), "Supported device types:\r\n");
        streamer_printf(streamer_get(), "  - *\r\n");
        for (const auto & deviceType : supportedDeviceTypes)
        {
            streamer_printf(streamer_get(), "  - %s\r\n", deviceType.c_str());
        }
        return CHIP_ERROR_INVALID_ARGUMENT;
    }

    const char * deviceType = argv[0];

    if (strcmp(deviceType, "*") != 0 && !chip::app::NoHooksDeviceFactory::GetInstance().IsValidDevice(deviceType))
    {
        streamer_printf(streamer_get(), "Unknown device type: %s\r\n", deviceType);
        return CHIP_ERROR_INVALID_ARGUMENT;
    }

    CHIP_ERROR err = SetDeviceTypeAndRestart(std::string(deviceType));
    if (err != CHIP_NO_ERROR)
    {
        streamer_printf(streamer_get(), "Failed to set device type '%s': %" CHIP_ERROR_FORMAT "\r\n", deviceType, err.Format());
        return err;
    }

    return CHIP_NO_ERROR;
}

} // namespace Shell
} // namespace chip
