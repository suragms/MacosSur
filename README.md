# MacosSur

MacosSur is an original Windows desktop utility with a compact Control Center for quick actions.

## Current features

- Open the Windows touch keyboard from the notification area.
- Lock the Windows session with the system LockWorkStation action.
- Switch between the original dark panel and MacosSur's custom translucent Glass theme.
- Use a small, keyboard-friendly Control Center panel with mouse support.

MacosSur is written in native Win32 C++ and uses Windows system components. It does not include WacOS source code or third-party Mac assets.

## Build

Requirements: Windows 10 or 11 and Visual Studio C++ Build Tools with the Windows SDK.

Run `build.cmd` from this folder. The executable is written to `bin\MacosSur.exe`.

Run `bin\MacosSur.exe`; its icon appears in the notification area. Click the icon to open Control Center. Right-click it to switch appearance, open the panel, or exit.

## License

MacosSur is licensed under the MIT License in `LICENSE`.
