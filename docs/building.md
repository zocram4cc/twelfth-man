# Build the DLL

Run the build script in the main folder of this repository. It makes `xinput1_3.dll`.

- **Linux:** install the 32-bit MinGW-w64 compiler, `i686-w64-mingw32-g++`, and run `./build.sh`.
- **Windows:** install [MSYS2](https://www.msys2.org) and run `pacman -S mingw-w64-i686-gcc` in its shell.
  Then run `powershell -ExecutionPolicy Bypass -File build.ps1`. Any other 32-bit MinGW-w64 g++ on your
  `PATH` works too, but Visual C++ does not.
