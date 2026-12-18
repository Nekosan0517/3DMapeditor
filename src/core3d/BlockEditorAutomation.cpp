#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/BlockEditorAutomation.h"

#include "core3d/BlockEditorSession.h"
#include "core3d/Camera3D.h"
#include "core3d/EditorWorkspace.h"
#include "core3d/ImGuiWidgets.h"
#include "core3d/JsonFileIO.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelEditor3D.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include <nlohmann/json.hpp>

namespace Core3D {

namespace {

using json = nlohmann::json;
constexpr float kDegToRad = 0.017453292519943295f;
constexpr float kMaxStepDt = 0.1f;

std::optional<AutomationCameraCue> ParseCameraCue(const json& parent) {
    if (!parent.contains("camera") || !parent["camera"].is_object()) {
        return std::nullopt;
    }
    const auto& c = parent["camera"];
    AutomationCameraCue cue;
    cue.yawDeg = c.value("yawDeg", cue.yawDeg);
    cue.pitchDeg = c.value("pitchDeg", cue.pitchDeg);
    cue.distance = c.value("distance", cue.distance);
    return cue;
}

} // namespace

bool BlockEditorAutomation::LoadFromFile(const std::string& filePathUtf8, std::string* outError) {
    json root;
    if (!JsonFileIO::ReadJsonFile(PathUtils::PathFromUtf8(filePathUtf8), root, "steps", outError)) {
        return false;
    }

    try {
        m_title = root.value("title", std::string("ブロック自動作成"));
        m_blockName = root.value("name", std::string("新しいブロック"));
        m_category = root.value("category", std::string{});
        m_resolution = BlockEditorSession::SanitizeResolution(root.value("resolution", 16));
        m_footprint = {};
        if (root.contains("footprint") && root["footprint"].is_array() && root["footprint"].size() >= 3) {
            const auto& fp = root["footprint"];
            m_footprint.x = static_cast<uint16_t>(std::clamp(fp[0].get<int>(), 1, 64));
            m_footprint.y = static_cast<uint16_t>(std::clamp(fp[1].get<int>(), 1, 64));
            m_footprint.z = static_cast<uint16_t>(std::clamp(fp[2].get<int>(), 1, 64));
        }
        m_hasOrientation = root.value("hasOrientation", true);
        m_autoSave = root.value("autoSave", true);
        m_overwrite = root.value("overwrite", true);
        if (root.contains("finalCamera") && root["finalCamera"].is_object()) {
            const auto& c = root["finalCamera"];
            AutomationCameraCue cue;
            cue.yawDeg = c.value("yawDeg", cue.yawDeg);
            cue.pitchDeg = c.value("pitchDeg", cue.pitchDeg);
            cue.distance = c.value("distance", cue.distance);
            m_finalCamera = cue;
        } else {
            m_finalCamera.reset();
        }

        m_steps.clear();
        m_totalVoxelOps = 0;
        for (const auto& stepJson : root["steps"]) {
            if (!stepJson.is_object()) {
                continue;
            }
            AutomationStep step;
            step.label = stepJson.value("label", std::string("編集ステップ"));
            step.detail = stepJson.value("detail", std::string{});
            step.camera = ParseCameraCue(stepJson);
            step.ratePerSec = (std::max)(10.0f, stepJson.value("ratePerSec", 900.0f));

            if (stepJson.contains("voxels") && stepJson["voxels"].is_array()) {
                step.voxels.reserve(stepJson["voxels"].size());
                for (const auto& vj : stepJson["voxels"]) {
                    if (!vj.is_object()) {
                        continue;
                    }
                    AutomationVoxelOp op;
                    op.coord.x = vj.value("x", 0);
                    op.coord.y = vj.value("y", 0);
                    op.coord.z = vj.value("z", 0);
                    op.color.r = static_cast<uint8_t>(std::clamp(vj.value("r", 200), 0, 255));
                    op.color.g = static_cast<uint8_t>(std::clamp(vj.value("g", 200), 0, 255));
                    op.color.b = static_cast<uint8_t>(std::clamp(vj.value("b", 200), 0, 255));
                    op.emissive = vj.value("emissive", false);
                    step.voxels.push_back(op);
                }
            }
            m_totalVoxelOps += step.voxels.size();
            m_steps.push_back(std::move(step));
        }

        m_loaded = true;
        return true;
    } catch (const std::exception& e) {
        if (outError) {
            *outError = std::string("スクリプト解析エラー: ") + e.what();
        }
        return false;
    }
}

void BlockEditorAutomation::Start(EditorWorkspace& workspace) {
    if (!m_loaded) {
        return;
    }
    workspace.SwitchTab(WorkspaceTab::BlockEditor);
    auto& session = workspace.GetBlockSession();
    session.StartNewBlock(m_resolution, m_footprint);
    session.BlockName() = m_blockName;
    session.BlockCategory() = m_category;
    session.HasOrientation() = m_hasOrientation;

    m_running = true;
    m_paused = false;
    m_completed = false;
    m_savedOk = false;
    m_windowOpen = true;
    m_stepCameraApplied = false;
    m_instantFinishRequested = false;
    m_currentStepIndex = 0;
    m_currentVoxelIndex = 0;
    m_placedVoxelOps = 0;
    m_voxelAccumulator = 0.0f;
    m_hasLastTick = false;
    m_savedPathUtf8.clear();
    m_logs.clear();

    PushLog("ブロック編集モードへ切替");
    PushLog("ブロック設定: " + m_blockName + " (" + BlockEditorSession::FormatResolutionLabel(m_resolution) + ")");
}

void BlockEditorAutomation::Update(EditorWorkspace& workspace) {
    if (!m_running || m_completed) {
        return;
    }
    if (workspace.GetActiveTab() != WorkspaceTab::BlockEditor) {
        workspace.SwitchTab(WorkspaceTab::BlockEditor);
    }

    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_hasLastTick) {
        dt = std::chrono::duration<float>(now - m_lastTick).count();
        dt = std::clamp(dt, 0.001f, kMaxStepDt);
    }
    m_lastTick = now;
    m_hasLastTick = true;

    if (m_paused && !m_instantFinishRequested) {
        return;
    }

    if (m_instantFinishRequested) {
        while (m_currentStepIndex < m_steps.size()) {
            const auto& step = m_steps[m_currentStepIndex];
            const size_t remaining = step.voxels.size() - m_currentVoxelIndex;
            if (remaining > 0) {
                PlaceVoxelBatch(workspace, step, remaining);
            }
            PushLog("完了: " + step.label);
            ++m_currentStepIndex;
            m_currentVoxelIndex = 0;
            m_stepCameraApplied = false;
        }
        m_instantFinishRequested = false;
        FinishScript(workspace);
        return;
    }

    if (m_currentStepIndex >= m_steps.size()) {
        FinishScript(workspace);
        return;
    }

    const auto& step = m_steps[m_currentStepIndex];
    if (!m_stepCameraApplied) {
        PushLog("開始: " + step.label);
        if (step.camera) {
            ApplyCameraCue(workspace, *step.camera);
        }
        m_stepCameraApplied = true;
    }

    m_voxelAccumulator += step.ratePerSec * m_speedMultiplier * dt;
    const size_t batch = static_cast<size_t>(m_voxelAccumulator);
    if (batch > 0) {
        m_voxelAccumulator -= static_cast<float>(batch);
        const size_t remaining = step.voxels.size() - m_currentVoxelIndex;
        const size_t toPlace = (std::min)(batch, remaining);
        if (toPlace > 0) {
            PlaceVoxelBatch(workspace, step, toPlace);
        }
    }

    if (m_currentVoxelIndex >= step.voxels.size()) {
        PushLog("完了: " + step.label);
        ++m_currentStepIndex;
        m_currentVoxelIndex = 0;
        m_stepCameraApplied = false;
        m_voxelAccumulator = 0.0f;
        if (m_currentStepIndex >= m_steps.size()) {
            FinishScript(workspace);
        }
    }
}

void BlockEditorAutomation::ApplyCameraCue(EditorWorkspace& workspace, const AutomationCameraCue& cue) const {
    auto& editor = workspace.GetBlockEditor();
    const float voxelSize = editor.GetMap().GetVoxelSize();
    const BlockFootprint fp = m_footprint.Sanitized();
    const Vec3 center(
        static_cast<float>(m_resolution * fp.x) * 0.5f * voxelSize,
        static_cast<float>(m_resolution * fp.y) * 0.5f * voxelSize,
        static_cast<float>(m_resolution * fp.z) * 0.5f * voxelSize);
    editor.GetCamera().SetOrbitView(center, cue.yawDeg * kDegToRad, cue.pitchDeg * kDegToRad, cue.distance);
}

void BlockEditorAutomation::PlaceVoxelBatch(EditorWorkspace& workspace, const AutomationStep& step, size_t count) {
    auto& editor = workspace.GetBlockEditor();
    auto& map = editor.GetMap();
    for (size_t i = 0; i < count && m_currentVoxelIndex < step.voxels.size(); ++i, ++m_currentVoxelIndex) {
        const auto& op = step.voxels[m_currentVoxelIndex];
        VoxelBlock b;
        b.coord = op.coord;
        b.blockId = BlockEditorSession::kPaintVoxelBlockId;
        b.useCustomColor = true;
        b.customColor = op.color;
        b.isEmissive = op.emissive;
        map.SetBlock(b);
        m_lastCoord = op.coord;
        m_lastColor = op.color;
        ++m_placedVoxelOps;
    }
    editor.PaintColor() = m_lastColor;
    editor.SetActiveLayerY(m_lastCoord.y);
    editor.SetStatusMessage("[自動操作] " + step.label + " (" +
        std::to_string(m_currentVoxelIndex) + "/" + std::to_string(step.voxels.size()) + ")");
}

void BlockEditorAutomation::FinishScript(EditorWorkspace& workspace) {
    m_running = false;
    m_completed = true;
    if (m_finalCamera) {
        ApplyCameraCue(workspace, *m_finalCamera);
    }

    auto& session = workspace.GetBlockSession();
    if (m_autoSave) {
        bool ok = session.RequestSave();
        if (!ok && session.HasPendingOverwriteConfirm() && m_overwrite) {
            ok = session.ConfirmOverwriteSave();
        }
        m_savedOk = ok;
        m_savedPathUtf8 = session.BuildPreviewRelativeSavePath();
        PushLog(ok ? ("保存完了: " + m_savedPathUtf8) : "保存失敗");
    } else {
        PushLog("全ステップ完了（未保存）");
    }
}

void BlockEditorAutomation::PushLog(const std::string& entry) {
    m_logs.push_back(entry);
    if (m_logs.size() > 32) {
        m_logs.erase(m_logs.begin());
    }
}

void BlockEditorAutomation::RenderMonitorWindow(int screenWidth, int screenHeight, float topOffsetY) {
    if (!m_loaded || !m_windowOpen) {
        return;
    }

    const float winW = (std::min)(ImGuiWidgets::Scaled(390.0f), static_cast<float>(screenWidth) * 0.42f);
    const float winH = (std::min)(ImGuiWidgets::Scaled(420.0f), static_cast<float>(screenHeight) - topOffsetY - ImGuiWidgets::Scaled(20.0f));
    const float margin = ImGuiWidgets::Scaled(12.0f);
    ImGui::SetNextWindowPos(ImVec2(margin, static_cast<float>(screenHeight) - winH - margin), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.92f);

    if (ImGui::Begin("自動操作モニター（操作画面）", &m_windowOpen)) {
        ImGui::Text("%s", m_title.c_str());
        ImGui::SameLine();
        if (m_completed) {
            ImGui::TextColored(ImVec4(0.45f, 0.92f, 0.55f, 1.0f), "[完了]");
        } else if (m_paused) {
            ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.35f, 1.0f), "[一時停止]");
        } else {
            ImGui::TextColored(ImVec4(0.45f, 0.82f, 1.0f, 1.0f), "[実行中]");
        }

        const float progress = (m_totalVoxelOps > 0)
            ? static_cast<float>(m_placedVoxelOps) / static_cast<float>(m_totalVoxelOps)
            : (m_completed ? 1.0f : 0.0f);
        char overlay[64];
        std::snprintf(overlay, sizeof(overlay), "%zu / %zu ボクセル (%.0f%%)",
            m_placedVoxelOps, m_totalVoxelOps, progress * 100.0f);
        ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), overlay);

        ImGui::Separator();
        if (!m_completed && m_currentStepIndex < m_steps.size()) {
            const auto& step = m_steps[m_currentStepIndex];
            ImGui::TextColored(ImVec4(1.0f, 0.90f, 0.50f, 1.0f),
                "現在の操作 (%zu/%zu): %s", m_currentStepIndex + 1, m_steps.size(), step.label.c_str());
            if (!step.detail.empty()) {
                ImGui::TextWrapped("%s", step.detail.c_str());
            }
        } else if (m_completed) {
            ImGui::TextColored(ImVec4(0.55f, 0.95f, 0.65f, 1.0f), "保存先: %s", m_savedPathUtf8.c_str());
            ImGui::TextDisabled("右ドラッグでカメラ回転し、側面・上下の年輪を確認できます");
        }

        ImGui::ColorButton("##curColor", ImGuiWidgets::ToImVec4(m_lastColor),
            ImGuiColorEditFlags_NoTooltip, ImVec2(ImGuiWidgets::Scaled(22.0f), ImGuiWidgets::Scaled(22.0f)));
        ImGui::SameLine();
        ImGui::Text("RGB(%u, %u, %u)  座標(%d, %d, %d)",
            static_cast<unsigned>(m_lastColor.r),
            static_cast<unsigned>(m_lastColor.g),
            static_cast<unsigned>(m_lastColor.b),
            m_lastCoord.x, m_lastCoord.y, m_lastCoord.z);

        if (!m_completed) {
            if (ImGui::Button(m_paused ? "再開" : "一時停止")) {
                m_paused = !m_paused;
            }
            ImGui::SameLine();
            if (ImGui::Button("0.5x")) m_speedMultiplier = 0.5f;
            ImGui::SameLine();
            if (ImGui::Button("1x")) m_speedMultiplier = 1.0f;
            ImGui::SameLine();
            if (ImGui::Button("3x")) m_speedMultiplier = 3.0f;
            ImGui::SameLine();
            if (ImGui::Button("即時完了")) {
                m_instantFinishRequested = true;
            }
        }

        ImGui::Separator();
        ImGui::TextDisabled("ステップ一覧:");
        for (size_t i = 0; i < m_steps.size(); ++i) {
            const bool done = m_completed || i < m_currentStepIndex;
            const bool active = !m_completed && i == m_currentStepIndex;
            const ImVec4 col = done
                ? ImVec4(0.52f, 0.90f, 0.58f, 1.0f)
                : (active ? ImVec4(1.0f, 0.88f, 0.42f, 1.0f) : ImVec4(0.65f, 0.68f, 0.72f, 1.0f));
            const char* mark = done ? "[済]" : (active ? "[実行]" : "[待機]");
            ImGui::TextColored(col, "%s %zu. %s", mark, i + 1, m_steps[i].label.c_str());
        }

        ImGui::Separator();
        ImGui::TextDisabled("操作ログ:");
        if (ImGui::BeginChild("##auto_logs", ImVec2(0.0f, 0.0f), true)) {
            for (const auto& line : m_logs) {
                ImGui::TextUnformatted(line.c_str());
            }
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f) {
                ImGui::SetScrollHereY(1.0f);
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

} // namespace Core3D
