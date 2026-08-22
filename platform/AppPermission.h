#pragma once

namespace AppPermission
{
    bool CanWriteToAppDir();
    bool IsRunningAsAdmin();
    bool RestartAsAdmin();
}
