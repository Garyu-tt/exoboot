# Third-party notices

`puff.c` and `puff.h` are the original zlib 1.3.1 `contrib/puff` sources by
Mark Adler. Their copyright and permissive license are preserved in `puff.h`.
Source: https://github.com/madler/zlib/tree/v1.3.1/contrib/puff

Microsoft.Web.WebView2 1.0.3179.45 is obtained from the official NuGet package.
Its unmodified x64 loader is embedded in the application; the build copies the
package's `LICENSE.txt` into the distribution as `WebView2-LICENSE.txt`.
The Evergreen WebView2 Runtime is an external Microsoft runtime prerequisite,
not embedded in this compact executable. The app never installs it silently.

LLVM MinGW, CMake and Ninja run only on the Linux server. The Windows executable
statically links the toolchain's native C++/compiler/MinGW support libraries;
their LLVM and MinGW notices are retained in `licenses` in the portable release
and `third_party/licenses` in the source package. These support libraries are not
a compiler installation. The original build-tool licenses also remain in the
downloaded tool folders. No compiler or SDK is installed on the owner's laptop.
