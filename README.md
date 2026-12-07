# MacosSur

MacosSur is an original Windows desktop shell, built from scratch with native Win32 C++.

## Current features

- Open the Windows touch keyboard from the notification area.
- Lock the Windows session with the system LockWorkStation action.
- Switch among Light, Glass, Dark, and Midnight appearances.
- Use a Control Center with Touch Keyboard and Lock Screen actions.
- Open Files, Web, Notes, and Control Center from the new menu bar and Dock.
- See the battery percentage and clock in the menu bar.
- Open the Windows Notification Center from the menu bar clock.
- Open an Apps grid with File Explorer, Edge, Notepad, Calculator, Settings, Paint, Task View, Touch Keyboard, Search, Widgets, and Voice Typing shortcuts.
- Open the Apps grid from the Dock or the MacosSur menu bar label.

MacosSur is written in native Win32 C++ and uses Windows system components. It does not include WacOS source code or third-party Mac assets.

## Build

Requirements: Windows 10 or 11 and Visual Studio C++ Build Tools with the Windows SDK.

Run `build.cmd` from this folder. The executable is written to `bin\MacosSur.exe`.

Run `bin\MacosSur.exe`; the menu bar, Dock, and Control Center appear. Click the Apps icon in the Dock or the MacosSur label to open the app grid. Click the clock to open Windows Notification Center. Right-click the notification-area icon to choose an appearance, open Control Center, or exit. MacosSur is being expanded in stages; other WacOS feature areas are not included yet.

## License

MacosSur is licensed under the MIT License in `LICENSE`.
