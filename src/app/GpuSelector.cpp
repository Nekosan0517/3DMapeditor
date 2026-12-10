#include "app/GpuSelector.h"

#include <dxgi1_6.h>
#include <wrl/client.h>

namespace GpuSelector {

namespace {

using Microsoft::WRL::ComPtr;

bool SameLuid(const LUID& a, const LUID& b) {
    return a.LowPart == b.LowPart && a.HighPart == b.HighPart;
}

} // namespace

int SelectBestD3D11AdapterIndex() {
    ComPtr<IDXGIFactory1> factory1;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory1))) || !factory1) {
        return -1;
    }

    bool hasPreferredLuid = false;
    LUID preferredLuid{};
    ComPtr<IDXGIFactory6> factory6;
    if (SUCCEEDED(factory1.As(&factory6)) && factory6) {
        for (UINT idx = 0; ; ++idx) {
            ComPtr<IDXGIAdapter1> prefAdapter;
            if (FAILED(factory6->EnumAdapterByGpuPreference(
                    idx,
                    DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                    IID_PPV_ARGS(&prefAdapter))) || !prefAdapter) {
                break;
            }
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(prefAdapter->GetDesc1(&desc)) && (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                preferredLuid = desc.AdapterLuid;
                hasPreferredLuid = true;
                break;
            }
        }
    }

    int matchedPreferredIdx = -1;
    int bestFallbackIdx = -1;
    SIZE_T bestDedicatedVram = 0;
    SIZE_T bestSharedMem = 0;

    for (UINT i = 0; ; ++i) {
        ComPtr<IDXGIAdapter1> adapter;
        if (FAILED(factory1->EnumAdapters1(i, &adapter)) || !adapter) {
            break;
        }
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
            if (hasPreferredLuid && SameLuid(desc.AdapterLuid, preferredLuid)) {
                matchedPreferredIdx = static_cast<int>(i);
            }
            if (bestFallbackIdx < 0 ||
                desc.DedicatedVideoMemory > bestDedicatedVram ||
                (desc.DedicatedVideoMemory == bestDedicatedVram && desc.SharedSystemMemory > bestSharedMem)) {
                bestFallbackIdx = static_cast<int>(i);
                bestDedicatedVram = desc.DedicatedVideoMemory;
                bestSharedMem = desc.SharedSystemMemory;
            }
        }
    }

    return (matchedPreferredIdx >= 0) ? matchedPreferredIdx : bestFallbackIdx;
}

} // namespace GpuSelector
