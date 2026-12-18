#pragma once

#include "core3d/VoxelTypes.h"
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

class EditorWorkspace;

struct AutomationCameraCue {
    float yawDeg = -45.0f;
    float pitchDeg = 32.0f;
    float distance = 28.0f;
};

struct AutomationVoxelOp {
    VoxelCoord coord{};
    ColorRGB color{ 200, 200, 200 };
    bool emissive = false;
};

struct AutomationStep {
    std::string label;
    std::string detail;
    std::optional<AutomationCameraCue> camera;
    float ratePerSec = 900.0f;
    std::vector<AutomationVoxelOp> voxels;
};

// Drives Block Editor step-by-step from a JSON script and renders a live operation monitor window.
class BlockEditorAutomation {
public:
    bool LoadFromFile(const std::string& filePathUtf8, std::string* outError = nullptr);
    void Start(EditorWorkspace& workspace);
    void Update(EditorWorkspace& workspace);
    void RenderMonitorWindow(int screenWidth, int screenHeight, float topOffsetY);

    bool IsLoaded() const { return m_loaded; }
    bool IsRunning() const { return m_running; }
    bool IsCompleted() const { return m_completed; }

private:
    void ApplyCameraCue(EditorWorkspace& workspace, const AutomationCameraCue& cue) const;
    void PlaceVoxelBatch(EditorWorkspace& workspace, const AutomationStep& step, size_t count);
    void FinishScript(EditorWorkspace& workspace);
    void PushLog(const std::string& entry);

    std::string m_title = "ブロック自動作成";
    std::string m_blockName = "新しいブロック";
    std::string m_category;
    int m_resolution = 16;
    BlockFootprint m_footprint{};
    bool m_hasOrientation = true;
    bool m_autoSave = true;
    bool m_overwrite = true;
    std::optional<AutomationCameraCue> m_finalCamera;
    std::vector<AutomationStep> m_steps;

    bool m_loaded = false;
    bool m_running = false;
    bool m_paused = false;
    bool m_completed = false;
    bool m_savedOk = false;
    bool m_windowOpen = true;
    bool m_stepCameraApplied = false;
    bool m_instantFinishRequested = false;

    size_t m_currentStepIndex = 0;
    size_t m_currentVoxelIndex = 0;
    size_t m_totalVoxelOps = 0;
    size_t m_placedVoxelOps = 0;
    float m_voxelAccumulator = 0.0f;
    float m_speedMultiplier = 1.0f;

    VoxelCoord m_lastCoord{};
    ColorRGB m_lastColor{ 200, 200, 200 };
    std::string m_savedPathUtf8;
    std::vector<std::string> m_logs;

    std::chrono::steady_clock::time_point m_lastTick{};
    bool m_hasLastTick = false;
};

} // namespace Core3D

