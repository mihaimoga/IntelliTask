![IntelliTask.png](IntelliTask.png)

Download:
- [IntelliTaskSetup.msi](https://www.moga.doctor/freeware/IntelliTaskSetup.msi)
- [IntelliTask.zip](https://www.moga.doctor/freeware/IntelliTask.zip)

## Introduction

_IntelliTask_ is a free (as in “free speech” and also as in “free beer”) process/service manager. Running in the Microsoft Windows environment, its use is governed by [GNU General Public License v3.0](https://www.gnu.org/licenses/gpl-3.0.html). _IntelliTask_ is written in C++ and uses pure Win32 API and STL which ensures a higher execution speed and smaller program size. By optimizing as many routines as possible without losing user friendliness, _IntelliTask_ is trying to reduce the world carbon dioxide emissions. When using less CPU power, the PC can throttle down and reduce power consumption, resulting in a greener environment. I hope you enjoy _IntelliTask_ as much as I enjoy coding it!

_IntelliTask_ provides information about processes and services running on your computer. It also displays the most commonly used performance measures for processes. You can use _IntelliTask_ to monitor key indicators of your computer’s performance. You can see the status of the programs that are running and end programs that have stopped responding. You can also assess the activity of running processes using as many as fifteen parameters, and see graphs and data on CPU and memory usage. In addition, if you are connected to a network, you can view network status and see how your network is functioning.

## Getting started

### Install IntelliTask using the installer

- Download the installer
- Run the executable binary and follow the installation flow

The installer will likely require Administrative privileges in order to install _IntelliTask_ (and later, to update _IntelliTask_ or install or update plugins, or anything else that requires writing to the installation directory). If you do not have Administrative privileges, you either need to tell the installer to use a location where you do have write permission (though that may still ask for Administrator privileges), or you may choose not use the installer and instead run a portable edition from a directory where you have write permission.

### Install IntelliTask from zip

These instructions will allow you to run a portable or mini-portable (also called “minimalist”), without requiring administrative privileges.

- Create a new folder somewhere that you have write-permission
- Unzip the content into the new folder
- Run _IntelliTask_ from the new folder

The portable zip edition of _IntelliTask_ can be removed by deleting the directory they came in. If you manually set up file associations or context-menu entries in the OS, it is your responsibility to remove them yourself.

## Application's menu

The _IntelliTask_ menu features the application's most important functions:

- **Properties**: Shows file properties.
- **Kill process**: Kills selectedd process.
- **Device Manager**: Shows local computer devices, with a search box and buttons to copy or save the details of the selected device.
- **Installed Programs**: Shows computer installed programs (64-bit, 32-bit and current user) with their version, publisher, install date and size, sortable columns, a search box and a button to save the list as a CSV file.

## Roadmap

This is a list of ideas for future versions of _IntelliTask_. It is a plan and not a promise: the ideas have no dates or version numbers, their order can change, and some of them may never be built. Each idea starts from what _IntelliTask_ does today, so it is clear why it is worth the effort, and ends with a "Done when" check, so it is clear when it is finished.

An idea is a theme and not a single Pull Request. Split the one you like into small issues, one feature each, and read the [Contributing Rules](https://github.com/mihaimoga/IntelliTask/blob/main/CONTRIBUTING.md) first: an enhancement needs an issue that an administrator has approved (it then has the `Accepted` label).

### 1. A richer and faster process list

**Why.** The introduction speaks of "as many as fifteen parameters", but the process list has seven columns: PID, Process, CPU Usage, Mem Usage, Description, Company and Version. The parent process ID and the full file path are already collected, and the data model has a field for the priority, but none of them is shown. The refresh also does more work than it needs to, which does not fit a tool that wants to use as little CPU as possible.

- Let the user choose the columns and add more of them: parent PID, priority and full path first, then for example threads, handles, user name and 32-bit/64-bit, up to the fifteen of the introduction.
- Show memory correctly. The working set is kept in a 32-bit `DWORD`, so a process that uses 4 GB or more is shown with a wrong number. Use 64-bit counters and consider adding private bytes.
- Let the user change the refresh interval, which is fixed at one second today, and pause the refresh.
- Make the refresh cheaper. Every process of the snapshot is looked up by scanning the whole list, and the list is scanned again to find the terminated processes, so the work grows with the square of the number of processes; a map keyed by PID removes that. The seven column widths are also written to the registry after every refresh, while writing them when a width changes or when the program closes is enough.
- Show more for protected processes. They are opened with `PROCESS_QUERY_INFORMATION | PROCESS_VM_READ`, which Windows can refuse for system processes, and then their CPU, memory, path, description, company and version stay empty. Evaluate `PROCESS_QUERY_LIMITED_INFORMATION`, `QueryFullProcessImageName` (which also removes the `MAX_PATH` limit on the path) and an optional elevated mode: `EnableFullAccess()` exists in `IntelliTask.cpp`, but its call is commented out.

**Out of scope.** Kernel drivers and injecting code into other processes.

**Done when:** the user can pick at least fifteen columns, memory is correct above 4 GB, the refresh interval can be changed, the registry is no longer written at every refresh and, with several hundred processes running, _IntelliTask_ itself uses less CPU than before.

### 2. Safer and more capable process control

**Why.** **Kill process** is the command people come for, and today it is very blunt. The selected process is ended at once, without asking. When Windows refuses (for example with "access denied"), nothing at all is shown. Only that one process is ended, never its child processes. And the command can be reached only from the ribbon, because the process list has no context menu, no keyboard shortcut and no search.

- Ask for confirmation, naming the process, before it is ended, and report the Windows error text when it cannot be ended.
- End a process together with its child processes; the parent process ID is already known.
- Change the priority of the selected process.
- A context menu on the process list with the commands of the ribbon (**Properties** and **Kill process**) and a few more, such as _Open file location_ and _Copy path_, and the `Delete` key for **Kill process**.
- A search box that filters the list by name or PID and, later, by company or description.

**Out of scope.** Getting around the protection that Windows gives to its own processes.

**Done when:** a process cannot be ended by one wrong click, every failure is explained to the user, and the main commands can be reached from the ribbon, from the context menu and from the keyboard.

### 3. Services, performance graphs and network status

**Why.** The introduction describes a process/service manager with graphs of the CPU and memory usage and with the network status. Today _IntelliTask_ has the process list and two dialogs, **Device Manager** and **Installed Programs**: there is no services view, no graph and no network view yet. This idea makes the program match its description.

- A **Services** view with the name, description, status and start type of every Windows service, and start, stop and restart for the user who has the rights for it, with a clear message for the user who has not.
- A **Performance** view with graphs of the total and per-core CPU usage and of the memory usage, and a status bar with the number of processes, the CPU load and the memory in use (the status bar code in `CMainFrame::OnCreate` is commented out today). Sample and draw only while the graphs are visible, to keep the CPU use low. An optional notification-area (tray) icon with the CPU load can reuse the same measurements.
- A **Network** view with the data sent and received by each adapter and, to be evaluated, the process that owns each TCP and UDP connection.

**Out of scope.** Packet capture, network drivers and managing other computers.

**Done when:** each of the three views can be opened from the ribbon, and the introduction (here and in the User Manual) matches what the program does.

### 4. CPU details with libcpuid

**Why.** The [libcpuid](https://github.com/anrieff/libcpuid) library is already in the repository as a Git submodule, but `IntelliTask.vcxproj` does not use it yet. _IntelliTask_ shows how much CPU each process uses, yet nothing about the CPU itself.

- A **CPU** dialog, opened from the ribbon, with the vendor, the brand name, the number of cores and threads, the cache sizes and the supported instruction sets, and a button that copies the text to the clipboard.
- Decide how to build the library (a static library project in the solution, or only the source files that are needed) and keep the four build configurations working.
- Measure how much the executable grows and say it in the Pull Request, because a small program is part of the promise of the introduction.

**Out of scope.** Temperatures, fan speeds and anything else that needs a hardware driver.

**Done when:** the dialog works in the Debug and Release builds of Win32 and x64 and shows what `libcpuid` reports for the computer.

### 5. More from Installed Programs and Device Manager

**Status: done in version 1.35.** The text below was written before this version, so it describes both dialogs as they were then.

**Why.** Two of the four ribbon commands open dialogs that show little. **Installed Programs** lists only the display name of each entry under `HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall`, in alphabetical order (the sort is a bubble sort): no version, publisher, date or size. The key is read without choosing a registry view, so on 64-bit Windows the 64-bit build misses the 32-bit programs and the 32-bit build misses the 64-bit ones, and the programs installed only for the current user (`HKCU`) are not listed at all. **Device Manager** shows a tree of devices with the details of the selected one, but it has no search and no way to export.

- **Installed Programs**: sortable columns for version, publisher, install date and size; the 32-bit and 64-bit programs together; the programs of the current user; a search box; and a way to save the list, for example as a CSV file.
- **Device Manager**: a search box and a way to copy or save the details of the selected device.

**Out of scope.** Installing, repairing or uninstalling programs and changing drivers; Windows already has tools for that.

**Done when:** **Installed Programs** lists the programs of both registry views and of the current user, with the columns above, and both dialogs can export what they show.

### 6. A comfortable look: dark theme, high DPI, keyboard and languages

**Why.** _IntelliTask_ always uses the light native Windows look (`CMFCVisualManagerWindows`), so it ignores the dark mode of Windows. Its manifest declares system DPI awareness only, so Windows stretches the window when it is moved to a monitor with a different scale. The four main commands of the ribbon have no key tips. And the program is English only: the column titles and messages are written in the source code and not in resources.

- A dark theme that follows the Windows setting (or can be chosen) for the ribbon, the process list and the dialogs. Evaluate what MFC offers and what has to be drawn by hand.
- Per-monitor DPI awareness, tested at 100%, 125%, 150% and 200% scaling and with two monitors of different scales.
- Keyboard use and accessibility: key tips for all the ribbon commands, a visible focus, high-contrast colors, and accessible names for the controls so that screen readers can read them.
- Translations: move the column titles and messages from the source code to the string table, so that a language can be added by translating resources. The update library, _genUp4win_, already has its messages in several languages. Translations are one of the two kinds of Pull Request that do not need an issue (see the Contributing Rules).

**Out of scope.** Replacing MFC or adding a UI framework or a skinning library.

**Done when:** the program starts in the theme of Windows, looks sharp at 125% to 200% scaling on two monitors of different scales, can be used without a mouse, and has its texts in resources so that a translation can be added without changing the code.

### 7. Builds and releases that anyone can repeat

**Why.** Today a change is checked only on the computer of whoever makes it. The `.github` folder holds only `FUNDING.yml`, so nothing builds the program or a Pull Request automatically, there are no automated tests, and nothing in the repository builds the installer (`Setup\Setup.vdproj`) or the zip package.

- A GitHub Actions workflow that, for every push and Pull Request, checks out the submodules (`genUp4win`, and `libcpuid` once it is used), restores the NuGet packages of `packages.config` (`Microsoft.Web.WebView2` and `Microsoft.Windows.ImplementationLibrary`) and builds Debug and Release for Win32 and x64 with MSBuild. The solution also contains the `Setup` project, a `.vdproj` that MSBuild cannot build, so the workflow builds the `IntelliTask` and `genUp4win` projects.
- Keep the executables of every build as artifacts, pin the versions of the actions, and have Dependabot propose updates for them and for the submodules.
- Later: a CodeQL scan of the C++ code and a release workflow that builds the zip package from a tag and prints its SHA-256 checksum, the one the update check verifies.
- Automated tests for the parts that do not need a window, such as the CPU usage calculation, the process data and the sorting, once they are separated from the MFC views. Evaluate a small native test project.

**Out of scope.** Signing keys or any other secret in the repository.

**Done when:** every Pull Request shows whether the four configurations build, the executables of a build can be downloaded from it, and a release can be rebuilt from its tag.

### How the ideas fit together

The ideas do not depend strictly on each other, but some orders save work:

- Idea 7 makes all the others safer, because every Pull Request gets a build, and it does not touch the program, so it is a good first step and can start at any time.
- Ideas 1 and 2 change the same code (`ProcessView`, `ProcessList` and `MainFrame`). The faster refresh and the correct memory of idea 1 are a better base for the new columns, the search box and the context menu than the code of today.
- Ideas 3 and 4 add new windows. They should reuse the measurements and the dialog code that already exist and not start a second timer or a second set of counters.
- Idea 5 is independent and small.
- Idea 6 is best done after the new windows exist, so that the dark theme, the DPI work and the translations cover them from the start.

### Take part

Open an [issue](https://github.com/mihaimoga/IntelliTask/issues) or start a [discussion](https://github.com/mihaimoga/IntelliTask/discussions) to say which idea matters most to you, to propose a new one, or to argue that one should be dropped. If you send code, please follow the coding style of the [Contributing Rules](https://github.com/mihaimoga/IntelliTask/blob/main/CONTRIBUTING.md): tabs for indentation and braces on their own lines.

## Create and Submit your Pull Request

As noted in the [Contributing Rules](https://github.com/mihaimoga/IntelliTask/blob/main/CONTRIBUTING.md) for _IntelliTask_, all Pull Requests need to be attached to a issue on GitHub. So the first step is to create an issue which requests that the functionality be improved (if it was already there) or added (if it was not yet there); in your issue, be sure to explain that you have the functionality definition ready, and will be submitting a Pull Request. The second step is to use the GitHub interface to create the Pull Request from your fork into the main repository. The final step is to wait for and respond to feedback from the developers as needed, until such time as your PR is accepted or rejected.

## Acknowledges

This open source project uses the following libraries:

- Stefan-Mihai MOGA's [genUp4win](https://github.com/mihaimoga/genUp4win)
- PJ Naughter's [CHLinkCtrl](https://www.naughter.com/hlinkctrl.html)
- PJ Naughter's [CInstanceChecker](https://www.naughter.com/sinstance.html)
- PJ Naughter's [CVersionInfo](https://www.naughter.com/versioninfo.html)
- PJ Naughter's [DtWinVer](https://www.naughter.com/dtwinver.html)
- Mizan Rahman's [CWndResizer](https://www.codeproject.com/articles/MFC-C-Helper-Class-for-Window-Resizing)
