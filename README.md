# CD Art


Possible Result (burnt with this very software)
![Demo Art showing Fatui Harbingers burnt on CD](demo_art.jpg)

Compose visible artwork for the recording side of a CD-R or blank CD-RW. This desktop fork of [CDImage](https://github.com/arduinocelentano/cdimage) combines a Qt 6 editor, drive measurements, disc profiles, raw track export and writing.

**Never play an artwork disc or its raw track. The audio encodes the image as loud noise.**

![CD Art showing the built-in Midnight coast design](demo.png)

## Build and run on Linux

Install a C++20 compiler, Make and Qt 6 Base with qmake, Widgets and Concurrent. Drive operations require cdrtools `cdrecord` with MMC media reporting and access to the recorder at `/dev/srN`. Close other recording software before querying the drive.

```sh
mkdir -p build
(cd build && qmake6 ../cdimage.pro && make -j4)
./build/cd-art
```

```sh
# install cdrtools, a prerequisite for burning:
sudo pacman -S cdrtools
```

For drive measurements, install [disc-probe](https://github.com/Ashley-QwQ/disc-probe) with Python 3.11 or newer. The application checks beside the executable for `probe/bin/python`, then searches PATH for `disc-probe`. This is the revision used in testing.

```sh
uv venv build/probe
uv pip install --python build/probe/bin/python 'git+https://github.com/Ashley-QwQ/disc-probe.git@f71fea1e6d545f8fd985b1232c6b974605f646d4'
```

## Build on Windows

Use the [Qt Online Installer](https://www.qt.io/download-qt-installer) to install Qt Creator, a [Qt 6 desktop kit for Windows](https://doc.qt.io/qt-6/windows.html) with MinGW 64-bit and the matching MinGW toolchain. Qt Base includes Widgets, Concurrent and qmake. Use a C++20-capable kit.

In Qt Creator, open `cdimage.pro`, select the Desktop Qt 6 MinGW 64-bit kit, click **Configure Project**, then build and run in **Release** mode.

For a command-line build, open the matching Qt MinGW command prompt at the repository root. If the Qt prompt is missing, run the kit’s `bin\qtenv2.bat` from Command Prompt and add the matching MinGW `bin` folder to PATH. Check that `qmake`, `g++` and `mingw32-make` come from that kit.

```bat
mkdir build\windows
cd build\windows
qmake ..\..\cdimage.pro "CONFIG+=release" "CONFIG-=debug_and_release" "DESTDIR=bin"
mingw32-make -j4
bin\cd-art.exe
```

To run outside the Qt prompt, use [windeployqt](https://doc.qt.io/qt-6/windows-deployment.html) from that same build directory. Keep the resulting DLLs and plugin folders beside the executable.

```bat
windeployqt --release bin\cd-art.exe
```

### Windows recorder setup

CD Art lists optical drive letters and writes through Windows IMAPI2. It uses a closed data session for measurements and [track-at-once audio](https://learn.microsoft.com/en-us/windows/win32/api/imapi2/nn-imapi2-idiscformat2trackatonce) for artwork. The recorder must support the selected mode. Raw exports remain big-endian. Direct writes use the sample order required by the platform.

For **Create measurement disc**, **Check timing** and **Measure**, install Git and uv for Windows. Run these commands from the folder containing `cd-art.exe` in PowerShell. Keep the virtual environment there. Calibration from a saved summary or spokes and writing artwork work without Python.

```powershell
uv venv --python 3.12 probe
uv pip install --python .\probe\Scripts\python.exe 'git+https://github.com/Ashley-QwQ/disc-probe.git@f71fea1e6d545f8fd985b1232c6b974605f646d4'
```

Select the drive letter and close other disc software. If the drive is missing, use **Refresh**. Windows hardware writes remain unverified. Check spokes on a spare disc when switching recorders or write modes.

## imation CD-R

Under **Write**, select **imation CD-R**. A 79-minute burn at 16× on a PLDS DA8AESH confirmed the artwork alignment for a batch with ATIP `97:17:06` and lead-out `79:59:74`. Other batches can differ even with the same ATIP.

The preset includes the +0.133 byte first-turn correction. **CD-R 97-17-06 (measured)** retains the original measurement for comparison. Both use the same pitch curve. Look for **Angle correction active** in the preview.

## Make a disc

1. Select a recorder and click **Disc info**. Check the media details in **Activity**. A matching brand alone does not guarantee matching geometry.
2. Under **Artwork**, open a high-contrast image. Drag to move, scroll to zoom and double-click to center. The preview shows the writable ring. Physical contrast depends on dye and lighting.
3. Under **Write**, select a matching profile or calibrate a sample from the same batch. The default Verbatim CD-R profile is for CMC 97m26s66f. Select a speed your drive and media support.
4. Choose **Export raw track** or **Render and burn**. A 79-minute track needs 836,136,000 bytes. Allow 2 GB of temporary space if also preparing measurement media. Writing requires a blank disc with enough reported sectors and explicit confirmation. There is no erase or overburn step.

The app checks file length and recorder exit status. It cannot verify how the physical picture looks.

## Calibrate an unknown batch

1. Insert a blank 80-minute CD. **Calibrate → Create measurement disc** prepares 355,500 random-data sectors and writes them using IMAPI2 on Windows or `cdrecord -dao -xa` on Linux. This consumes one disc.
2. Reinsert that data disc. **Check timing** looks for constant angular velocity (CAV). Try another read speed if necessary. **Measure** uses the same speed and applies the resulting geometry. **Import disc-probe summary** accepts an existing complete CD data `summary.json`. Simulations, interrupted runs and audio fits are rejected.
3. Select **Calibration spokes** in Artwork. Burn another blank from the same batch at full length. Follow a spoke from 27 to 55 mm radius and estimate how far it turns. Enter the signed angle in Calibrate and apply the correction. If twist increases, undo the correction and try the opposite sign. This approximation depends on the disc geometry. Use **Contrast rings** to check visibility independently of angle.
4. Retest on fresh media and save the tuned profile under Write. Keep measurements and blanks from different batches separate.

With the local `probe` environment above, CD Art spaces the first two geometry samples at two and four turns when plain reads show at least eight sectors of read-ahead. This keeps short reads out of the PLDS drive’s cache. The standalone PATH fallback uses disc-probe defaults.

### Variable pitch

If disc-probe detects a change in pitch, keep its `correction.json` beside `summary.json`. Import the summary under **Calibrate**. The preview header shows **Angle correction active** when the renderer will apply the curve. Saving a profile embeds the curve, including when you adjust the first turn for spoke alignment. Choosing a constant-pitch profile clears the curve.

CD Art requires a completed fit with matching geometry and validation results. It holds the correction at the closest endpoint beyond the measured radii. Read timing alone cannot determine the absolute track offset, so check spokes on another blank before committing artwork.

## Tests

```sh
mkdir -p build/tests
cd build/tests
qmake6 ../../tests/tests.pro
make -j4
QT_QPA_PLATFORM=offscreen ./cd-art-tests
```

On Linux, set `FULL_RENDER=1` for a full 79-minute render with a fake recorder. Tests never require a drive. Hardware compatibility and final image quality still need a physical trial.

## Credits

[arduinocelentano](https://github.com/arduinocelentano/cdimage) created CDImage. Its spiral conversion and original presets draw on [unDEFER’s CD Paint](http://undefer.narod.ru/cdpaint/index.html) and the project was inspired by [argon’s experiments](https://www.instructables.com/Burning-visible-images-onto-CD-Rs-with-data-beta/). [Zaakkuu’s CD-R fork](https://github.com/Zaakkuu/cdimage-cdr) supplied the CMC profile, the half-delta adjustment and the spoke correction method. [Ashley-QwQ’s disc-probe](https://github.com/Ashley-QwQ/disc-probe) provides timing and geometry measurements.

[GPL-3.0-or-later](LICENSE)
