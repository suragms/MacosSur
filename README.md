# MacosSur

MacosSur is an original Windows desktop shell, built from scratch with native Win32 C++.

## Current features

- Open the Windows touch keyboard from the notification area.
- Lock the Windows session with the system LockWorkStation action.
- Switch among Light, Glass, Dark, Midnight, and the original WacOS style appearance.
- Use a Control Center with Touch Keyboard, Lock Screen, Windows lock screen personalization, Wi-Fi, Bluetooth, display, and sound actions.
- Browse folders in MacosSur Finder; open Web, Notes, Control Center, Apps, Downloads, and Recycle Bin from the Dock.
- Right-click Finder items to open them, preview files, copy their paths, view properties, or move them to the Recycle Bin.
- Create folders in Finder and rename selected items with `F2` or the context menu.
- Navigate Finder items with the arrow keys; Enter opens, Space previews, and Delete moves the selected item to the Recycle Bin.
- Sort Finder by Name, Kind, or Size by clicking a column heading; the sort choice is saved per Windows user.
- Copy, cut, and paste Finder files or folders with `Ctrl+C`, `Ctrl+X`, and `Ctrl+V`, including transfers to or from File Explorer.
- Move the Dock to the bottom, left, or right edge from the notification-area menu.
- Optionally hide the Dock until the pointer reaches its screen edge; this preference works with all three Dock positions.
- Save the selected appearance, Dock position, Hot Corners, and title bar theme per Windows user.
- Optionally start MacosSur when the current Windows user signs in; the tray menu can remove the entry again.
- Open the latest GitHub release from the tray menu to check for updates.
- Right-click Downloads in the Dock to open a stack of the eight most recently changed files.
- Show running-app indicators in the Dock; click Files, Web, or Notes to focus or minimize an existing window.
- See the clock and a live battery level icon in the menu bar.
- Open Windows network, sound, and power settings from matching menu bar status icons.
- Open the Windows Notification Center from the menu bar clock.
- Mirror the active classic Windows app's menu headings in the MacosSur menu bar and forward menu selections to that app.
- Use Spotlight-style search to launch matching MacosSur apps, find installed programs from both Start Menus, or search Windows-indexed files and folders.
- Open Spotlight with `Ctrl+Alt+Space` without replacing Windows' language-switch shortcut.
- Open the Apps grid with `Ctrl+Alt+L` from anywhere.
- Optionally enable Hot Corners for Mission Control, Spotlight, Launchpad, and Control Center.
- Optionally enable a Dynamic Island-style clipboard pill with up to five recent text items held in memory.
- Optionally tint native Windows app title bars to match the selected MacosSur appearance.
- Browse a scrollable Apps grid with Windows equivalents for Activity Monitor, Force Quit, Contacts, Music, Photos, Reminders, Screenshot, QuickTime Player, Terminal, and Time Machine, alongside File Explorer, Edge, Notepad, Calculator, Settings, Paint, Task View, Touch Keyboard, Search, Widgets, Voice Typing, Quick Look, Stage Manager, Copilot, Calendar, Clock, and Weather.
- Use Stage Manager to view up to nine open Windows app windows and bring one forward.
- View process CPU and working-set memory in MacosSur Activity Monitor, with an option to open Windows Task Manager.
- Use MacosSur Force Quit to close visible apps running as your Windows user, normally or with a confirmation before force termination; core shell processes are filtered out.
- Preview common image and text files in Quick Look, then open them in their Windows app.
- Open the Apps grid from the Dock or the MacosSur menu bar label.

MacosSur is written in native Win32 C++ and uses Windows system components. Its WacOS style appearance is an original palette and does not include WacOS source code or third-party Mac assets.

## Build

Requirements: Windows 10 or 11 and Visual Studio C++ Build Tools with the Windows SDK.

Run `build.cmd` from this folder. The executable is written to `bin\MacosSur.exe`.

## Install

For a per-user install without administrator rights, download `MacosSur.exe`, `install.cmd`, `install.ps1`, `uninstall.cmd`, and `uninstall.ps1` from a release into one folder, then run `install.cmd`. MacosSur and Start Menu shortcuts are placed under your user profile. Choose **Start MacosSur at sign-in** in its notification-area menu if desired. To remove it, use the Start Menu's **Uninstall MacosSur** shortcut or run `uninstall.cmd`; saved preferences remain in `%LOCALAPPDATA%\MacosSur`.

Run `bin\MacosSur.exe`; the menu bar, Dock, and Control Center appear. In Control Center, Lock Screen uses Windows' secure lock action; Lock Screen appearance opens Windows personalization for its lock screen background and options. Click Files in the Dock to browse Home, Desktop, Documents, Downloads, Pictures, and Music in Finder; enter a path in its address field to navigate directly. Use New Folder or press `F2` on a selected item to organize files. In Finder, click Name, Kind, or Size to sort; the sort choice persists for your Windows user. Use the arrow keys to select an item, Enter to open it, Space to preview supported files in Quick Look, Delete to move it to the Recycle Bin, and `Ctrl+C`/`Ctrl+X`/`Ctrl+V` to copy, cut, and paste files or folders. These file transfers work with File Explorer too. Right-click a Finder item to open it, preview it, copy its path, copy or cut it, rename it, view properties, or move it to the Recycle Bin. Use Activity Monitor to see CPU and working-set memory readings for accessible processes; its button opens Windows Task Manager. Click the search icon or press `Ctrl+Alt+Space` to open Spotlight, or press `Ctrl+Alt+L` / use Apps in the Dock to open the app grid. Scroll the app grid to browse the additional Windows app equivalents. Spotlight launches matching MacosSur apps, opens matching shortcuts from your Windows Start Menu, and passes other searches to Windows Search. Stage Manager shows a selectable list of open app windows. Force Quit lists visible apps from your Windows account; choose Close normally or confirm Force Quit to end the selected app. The AI Assistant shortcut opens Microsoft Copilot in the default browser. Click the clock to open Windows Notification Center. Right-click the notification-area icon to choose an appearance, Dock position, auto-hide the Dock, toggle Hot Corners, theme native app title bars, enable clipboard history, start MacosSur at sign-in, open the latest release page for updates, open Control Center, or exit. The sign-in entry points to the current EXE location, so remove it from the tray menu before moving the executable. Clipboard history is opt-in, text-only, limited to five items, and cleared when disabled or MacosSur exits; click the centered pill to restore an earlier item to the Windows clipboard. When Hot Corners are enabled: top-left opens Mission Control, top-right opens Spotlight, bottom-left opens Launchpad, and bottom-right opens Control Center. MacosSur is being expanded in stages; other WacOS feature areas are not included yet.

## License

MacosSur is licensed under the MIT License in `LICENSE`.
