Place IBM Plex Sans Condensed font files here (e.g., IBMPlexSansCondensed-Regular.ttf, IBMPlexSansCondensed-Medium.ttf, IBMPlexSansCondensed-SemiBold.ttf).
CMake and GitHub Actions automatically copy this folder to fonts/ next to BoringAudioPlayer.exe, and Renderer::createTextFormats() loads them privately at startup via AddFontResourceExW.
