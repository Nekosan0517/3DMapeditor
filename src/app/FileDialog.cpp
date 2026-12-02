#include "app/FileDialog.h"
#include "DxLib.h"
#include <windows.h>
#include <commdlg.h>

namespace FileDialog {

std::string Show(bool isSave, const char* filter, const char* defaultName, const char* defaultExt) {
    OPENFILENAMEA ofn;
    char szFile[MAX_PATH] = {};
    if (defaultName != nullptr && defaultName[0] != '\0') {
        strncpy_s(szFile, defaultName, _TRUNCATE);
    }

    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetMainWindowHandle();
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.lpstrDefExt = defaultExt;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (isSave) {
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
        if (GetSaveFileNameA(&ofn) == TRUE) {
            return std::string(ofn.lpstrFile);
        }
    }
    else {
        if (GetOpenFileNameA(&ofn) == TRUE) {
            return std::string(ofn.lpstrFile);
        }
    }

    return "";
}

} // namespace FileDialog
