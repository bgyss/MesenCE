## Windows

1) In Visual Studio's installer (2022 or 2026), select "C++ Clang Compiler for Windows" and "MSBuild support for LLVM (clang-cl) toolset"  
   (the engines of the Nintendo DS and the Saturn are built with them, everything else with Microsoft's compiler)
2) Open the solution in Visual Studio
3) Compile as `Release`/`x64`
4) Set the startup project to the `UI` project and run

## Linux

To build under Linux you need a version of Clang or GCC that supports C++17.  

Additionally, SDL2 and the [.NET 10 SDK](https://learn.microsoft.com/en-us/dotnet/core/install/linux) must also be installed.

Once SDL2 and the .NET 10 SDK are installed, run `make` to compile with Clang.  
To compile with GCC instead, use `USE_GCC=true make`.  
**Note:** Mesen usually runs faster when built with Clang instead of GCC.


## macOS

To build macOS, install SDL2 (i.e via Homebrew) and the [.NET 10 SDK](https://dotnet.microsoft.com/en-us/download/dotnet/10.0).  

Once SDL2 and the .NET 10 SDK are installed, run `make`.