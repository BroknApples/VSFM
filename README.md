# VSFM (Very Simple File Merger)
## Overview
Merges multiple folders into one folder containing numbered files. Useful for image slideshow downloads or combining a multitude of numbered textbook page folder into one folder.
## Features
### Basic Use**
![BasicUse](bin/example_images/overview.png)
### Excluding Files
![ExcludingFiles](bin/example_images/excluding_files.png)
### Ordering Files
![Ordering](bin/example_images/ordering.png)
### Backups & Skipping Nested Folders
![Backups](bin/example_images/backups.png)
### Indexing
![Indexing](bin/example_images/indexing.png)
### Output
![Output](bin/example_images/output.png)
<!--- ![alt text](https://github.com/[username]/[reponame]/blob/[branch]/image.jpg?raw=true) = Add Images With This Method--->

## How to Use
1. Download the latest release zip and extract it anywhere.
2. Run 'VSFM.exe' (keep it inside the extracted folder, it needs the files next to it).
3. Browse to the folders you want to merge and click the '+' on each one, in the order they should be merged.
4. Pick where the files go with 'Browse...' or 'Use Current Folder'.
5. Click 'MERGE' and voila! Your files are now merged in order.

## Building From Source
**Requirements**
* Qt 6 (6.9+) for MinGW, from the Qt installer
* A MinGW g++ that supports C++17
* CMake 3.20+

NOTE: Change 'CMAKE_PREFIX_PATH' in 'CMakePresets.json' to your Qt install's 'lib/cmake' folder.

**Dev Build** (loads the QML straight from 'src/ui/', so UI changes don't need a rebuild)
```console
cmake --preset default
cmake --build build
```
The exe will be located in build/

**Release Package** (standalone folder + zip that runs on any Windows PC, nothing to install)
```console
cmake --preset release
cmake --build --preset release --target deploy
```
* Folder: build-release/deploy/VSFM/
* Zip: build-release/deploy/VSFM.zip

### Config
Settings are stored in 'config/config.json' next to the exe. If the file is missing, a default one is created on launch.

## License
[MIT License](https://github.com/BroknApples/VSFM/blob/main/LICENSE.md)