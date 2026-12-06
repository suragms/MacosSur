# MacosSur

MacosSur is an original Windows desktop utility with a compact Control Center for quick actions.

## Current features

- Open the Windows touch keyboard from the notification area.
- Lock the Windows session with the system LockWorkStation action.
- See the live battery percentage in the MacosSur top menu bar.
- Use a small, keyboard-friendly Control Center panel with mouse support.

MacosSur is written in native Win32 C++ and uses Windows system components. It does not include WacOS source code or third-party Mac assets.

## Build

Requirements: Windows 10 or 11 and Visual Studio C++ Build Tools with the Windows SDK.

Run `build.cmd` from this folder. The executable is written to `bin\MacosSur.exe`.

Run `bin\MacosSur.exe`; the top menu bar and Control Center appear. The battery percentage refreshes periodically and when Windows reports a power-state change. Click the four-dot Control Center button in the bar, or the notification-area icon, to reopen the panel. Right-click the notification-area icon to exit.

## License

MacosSur is licensed under the MIT License in `LICENSE`.
