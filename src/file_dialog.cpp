#include "../include/file_dialog.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <commdlg.h>

#pragma comment(lib, "comdlg32.lib")

std::string openScriptFileDialog(
    const std::string &title,
    const std::string &initialDirectory)
{
    char fileName[MAX_PATH * 4] = "";

    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = "Engine Simulator Scripts (*.mr)\0*.mr\0All files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = sizeof(fileName);
    ofn.lpstrInitialDir = initialDirectory.empty() ? nullptr : initialDirectory.c_str();
    ofn.lpstrTitle = title.c_str();

    // OFN_NOCHANGEDIR: the simulator relies on relative paths (../assets, ../es)
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;

    if (GetOpenFileNameA(&ofn) == TRUE) {
        return std::string(fileName);
    }

    return "";
}

#else

std::string openScriptFileDialog(const std::string &, const std::string &) {
    return "";
}

#endif
