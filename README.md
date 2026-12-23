# XHC HB03 pendant plugin for Mach3

A Mach3 plugin for the wireless XHC **HB03** pendant. The HB04 is the variant usually sold for Mach3; this project adds HB03 support to the ShuttlePro plugin from the Mach3 SDK.

## Status

Tested on one HB03 (USB `10CE:EB6E`) with one Mach3 installation:

- The screen shows work and machine positions.
- Every key sends the code listed below.
- Stop, X=0 and the wheel work in Mach3.

Not tested: the other key actions in Mach3, and the HB04.

**Try any key or wheel change with the motors disabled first.**

## Features

- Wheel jogs X, Y or Z in steps, following the axis selector. It does nothing in the Off, feed and spindle positions.
- Screen shows work and machine positions, overrides, feed, spindle speed and step size.
- Each key can be assigned an action in the plugin's **Config** dialog.
- Config shows whether the pendant is connected and the screen data is sending.

## Keys

| Key | Code | Default action |
|---|---|---|
| NO / YES | 17 / 16 | None |
| Stop | 01 | Stop |
| Start/Pause | 02 | Start or pause |
| Bar + play | 03 | Rewind |
| Probe tool | 04 | None |
| Arrow to target | 0C | Go to zero |
| Both /2 keys | 06, 07 | None |
| Tool safe-Z | 08 | Safe Z |
| X=0, Y=0, Z=0 | 09, 0A, 0B | Zero that axis |
| Origin | 05 | None |
| Left arrow | 0D | Jog increment down |
| Right arrow | 0E | Jog increment up |
| J | 0F | None |
| Spindle | 10 | Spindle on/off |

While Config is open, only Stop is acted on.

## Files you need to add

The build depends on third-party files that are not included here. Get them from the Mach3 plugin SDK and copy them in:

| Put in | What | From |
|---|---|---|
| `mach3_info\SDK\MachIncludes` | Mach3 headers | The 2007 Mach3 SDK |
| `mach3_info\SDK\MachIncludes2009` | Newer Mach3 headers | The `MachIncludes` folder of the 2009 MachPluginWizard |
| `mach3_info\SDK\ShuttlePro` | `hid.lib`, `hidpi.h`, `hidsdi.h`, `hidusage.h`, `res\ShuttlePro v2.bmp` | The SDK's ShuttlePro sample |

## Build

Needs Visual Studio 2022 Build Tools with the C++ MFC component. Run:

```powershell
.\build_shuttle.bat
```

The plugin is written to `mach3_info\SDK\ShuttlePro.dll`, with its type library `MachDevice.tlb` in `mach3_info\SDK\ShuttlePro`.

`MachDevice.vcxproj` has a fixed path to the MFC headers of MSVC `14.44.35207`. Change it if your toolset version differs.

## Install

1. Close Mach3.
2. Back up any `ShuttlePro.dll` already in `C:\Mach3\PlugIns` to another folder.
3. Copy the new `ShuttlePro.dll` into `C:\Mach3\PlugIns`. `MachDevice.tlb` must be there too.
4. Start Mach3 and open the plugin's Config to check the status line.

To roll back, close Mach3 and copy your backup over the new DLL.

## Tests

From a *x86 Native Tools Command Prompt for VS 2022*, in the `tests` folder:

```bat
cl /nologo /EHsc /W4 pendant_decode_test.cpp
pendant_decode_test.exe ..\hb03_monitor.csv

cl /nologo /EHsc /W4 pendant_screen_test.cpp ..\mach3_info\SDK\ShuttlePro\hid.lib
pendant_screen_test.exe
```

`pendant_screen_test.exe --send` also puts test numbers on a connected pendant. Close Mach3 first, or it overwrites them.

## Troubleshooting

| Problem | Check |
|---|---|
| "Pendant NOT connected" | Unplug and replug the USB receiver. |
| Pendant not paired | Replug the receiver, hold **NO** and the left arrow together, and wait for **OK** to light. From the NcStudio driver notes; not tried here. |
| A key does nothing and its LED stays off | The pendant did not detect the press; look at the key contact. |

## Implementation notes

- **Screen format:** the public protocol notes give the HB03 short position fields, but this pendant reads the long HB04 ones (`HB03_LONG_POSITIONS` in `PendantScreen.h`).
- **Mach3 structures:** the 2007 SDK `TrajectoryControl.h` does not match this Mach3. `Planner.cpp` uses the headers in `MachIncludes2009`.
- **Hidden window:** the plugin's timer window must not be a child of Mach3's view, because the two MFC versions lay out window objects differently.

## References

- [openxhc](https://github.com/moonglow/openxhc)
- [xhc4mach](https://github.com/Shaeto/xhc4mach)

## Licence

The plugin is based on the ShuttlePro sample from the Mach3 plugin SDK. The files added for HB03 support are MIT licensed, as listed in [LICENSE](LICENSE). No licence is granted here for the sample code or for any third-party files.
