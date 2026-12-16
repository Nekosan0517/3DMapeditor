#include "app/FileDialog.h"

#include "core3d/GpuDevice.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelEditorTypes.h"
#include <windows.h>
#include <commdlg.h>
#include <vector>

namespace FileDialog {

namespace {

constexpr char kJsonDialogFilter[] = "JSONファイル (*.json)\0*.json\0すべてのファイル (*.*)\0*.*\0";

std::vector<wchar_t> Utf8FilterToWide(const char* filter) {
    std::vector<wchar_t> result;
    if (!filter) {
        return result;
    }
    const char* p = filter;
    while (*p != '\0') {
        const std::wstring segment = Core3D::PathUtils::Utf8ToWide(p);
        result.insert(result.end(), segment.begin(), segment.end());
        result.push_back(L'\0');
        while (*p != '\0') {
            ++p;
        }
        ++p;
    }
    result.push_back(L'\0');
    return result;
}

struct DialogFilterSpec {
    std::string filterStorage;
    const char* staticFilter = nullptr;
    const char* defaultName = "";
    const char* defaultExt = "";

    const char* GetFilterPtr() const {
        return filterStorage.empty() ? staticFilter : filterStorage.c_str();
    }
};

DialogFilterSpec BuildFilterSpec(Core3D::FileDialogKind kind) {
    DialogFilterSpec spec;
    switch (kind) {
    case Core3D::FileDialogKind::Model3D:
        spec.filterStorage = Core3D::PathUtils::BuildSupportedModelDialogFilter();
        spec.defaultName = "";
        spec.defaultExt = "glb";
        break;
    case Core3D::FileDialogKind::Json:
    default:
        spec.staticFilter = kJsonDialogFilter;
        spec.defaultName = "voxel_map.json";
        spec.defaultExt = "json";
        break;
    }
    return spec;
}

} // namespace

bool Show(bool isSave, Core3D::FileDialogKind kind, std::string& outPath) {
    outPath.clear();

    const DialogFilterSpec spec = BuildFilterSpec(kind);

    OPENFILENAMEW ofn{};
    wchar_t szFile[MAX_PATH] = {};
    const std::wstring wideDefaultName =
        (spec.defaultName && spec.defaultName[0] != '\0')
            ? Core3D::PathUtils::Utf8ToWide(spec.defaultName)
            : std::wstring{};
    if (!wideDefaultName.empty()) {
        wcsncpy_s(szFile, wideDefaultName.c_str(), _TRUNCATE);
    }

    const std::vector<wchar_t> wideFilter = Utf8FilterToWide(spec.GetFilterPtr());
    const std::wstring wideDefaultExt =
        (spec.defaultExt && spec.defaultExt[0] != '\0')
            ? Core3D::PathUtils::Utf8ToWide(spec.defaultExt)
            : std::wstring{};

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = static_cast<HWND>(Core3D::GpuDevice::GetNativeHwnd());
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = wideFilter.empty() ? nullptr : wideFilter.data();
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = wideDefaultExt.empty() ? nullptr : wideDefaultExt.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (isSave) {
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
        if (GetSaveFileNameW(&ofn) == TRUE) {
            outPath = Core3D::PathUtils::WideToUtf8(ofn.lpstrFile);
            return true;
        }
    }
    else {
        if (GetOpenFileNameW(&ofn) == TRUE) {
            outPath = Core3D::PathUtils::WideToUtf8(ofn.lpstrFile);
            return true;
        }
    }

    return false;
}

} // namespace FileDialog
