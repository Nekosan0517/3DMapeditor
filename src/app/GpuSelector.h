#pragma once

namespace GpuSelector {

// Queries DXGI to find the highest-performance hardware adapter index in EnumAdapters1 order.
// Works across NVIDIA, AMD, Intel Arc, and single-GPU PCs; returns -1 to fall back to DxLib default.
int SelectBestD3D11AdapterIndex();

} // namespace GpuSelector
