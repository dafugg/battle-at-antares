#pragma once

namespace crash_dump {
    // Writes a minidump into <folder>\crashes when the process crashes or aborts. `folder` (may be
    // null): the folder that gets crashes\, else the executable's.
    bool Install_Windows_Handler(const wchar_t* folder = nullptr);
    // Test only: a dump of every thread, now, into the same crashes\ (hang-<time>.dmp), for a
    // process that hangs instead of crashing. False when the handler isn't installed or it failed.
    bool Write_Hang_Dump();
}
