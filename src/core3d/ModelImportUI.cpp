#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelImportUI.h"

#include "core3d/ImGuiWidgets.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <string>

namespace Core3D {
namespace ModelImportUI {

namespace {

constexpr ImVec4 kConfirmBtnColor(0.18f, 0.58f, 0.36f, 1.0f);
constexpr ImVec4 kCancelBtnColor(0.55f, 0.24f, 0.24f, 1.0f);
constexpr ImVec4 kWarnColor(1.0f, 0.78f, 0.30f, 1.0f);
constexpr ImVec4 kGizmoActiveColor(0.20f, 0.52f, 0.78f, 1.0f);
constexpr ImVec4 kGizmoStatusColor(0.45f, 0.92f, 1.0f, 1.0f);

void DrawGizmoModeButtons(ModelImportSession& session, float btnWidth, const char* idSuffix) {
    ImGui::PushID(idSuffix);
    const ModelGizmoMode mode = session.GetGizmoMode();
    if (ImGuiWidgets::DrawHighlightButton("移動 (W)", mode == ModelGizmoMode::Translate, kGizmoActiveColor, ImVec2(btnWidth, 0.0f))) {
        session.SetGizmoMode(ModelGizmoMode::Translate);
    }
    ImGui::SameLine();
    if (ImGuiWidgets::DrawHighlightButton("回転 (E)", mode == ModelGizmoMode::Rotate, kGizmoActiveColor, ImVec2(btnWidth, 0.0f))) {
        session.SetGizmoMode(ModelGizmoMode::Rotate);
    }
    ImGui::SameLine();
    if (ImGuiWidgets::DrawHighlightButton("非表示 (Q)", mode == ModelGizmoMode::None, kGizmoActiveColor, ImVec2(btnWidth, 0.0f))) {
        session.SetGizmoMode(ModelGizmoMode::None);
    }
    ImGui::PopID();
}

void RenderPreviewHud(ModelImportSession& session, float topOffsetY) {
    ImGui::SetNextWindowPos(ImVec2(ImGuiWidgets::Scaled(10.0f), topOffsetY), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.78f);
    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoNav |
        ImGuiWindowFlags_NoMove;

    if (ImGui::Begin("##ModelImportHud", nullptr, flags)) {
        const BlockFootprint fp = session.GetFootprint().Sanitized();
        const std::string fpLabel = FormatFootprint(fp);
        const char* title = session.IsEditingExistingBlock()
            ? "3Dモデル配置・サイズ調整プレビュー"
            : "3Dモデル読込プレビュー";
        ImGui::Text("%s [%s ブロック]", title, fpLabel.c_str());
        ImGui::SameLine(0.0f, ImGuiWidgets::Scaled(14.0f));
        DrawGizmoModeButtons(session, 0.0f, "HudGizmo");
        ImGui::Separator();
        ImGui::Text("ギズモ: 左ドラッグ 無限段階調整 | 右クリック/Esc ドラッグ戻し | W 移動 / E 回転 / Q 非表示");
        ImGui::Text("カメラ: 右ドラッグ 回転 | 中ドラッグ 移動 | ホイール 拡大縮小 | R 視点リセット | Esc 閉じる");

        const auto& gizmo = session.GetGizmoState();
        if (gizmo.isDragging) {
            const char* hName = ModelTransformGizmo::HandleToDisplayName(gizmo.dragHandle);
            if (gizmo.mode == ModelGizmoMode::Translate) {
                ImGui::TextColored(kGizmoStatusColor, "平行移動中 [%s]: dX %+.3f  dY %+.3f  dZ %+.3f",
                    hName, gizmo.dragCurrentDelta.x, gizmo.dragCurrentDelta.y, gizmo.dragCurrentDelta.z);
            }
            else if (gizmo.mode == ModelGizmoMode::Rotate) {
                const float deg = gizmo.dragAccumulatedRad * ModelTransformGizmo::kRadToDeg;
                ImGui::TextColored(kGizmoStatusColor, "自由回転中 [%s]: %+.2f°（無限段階）", hName, deg);
            }
        }
        else if (gizmo.hoveredHandle != ModelGizmoHandle::None) {
            const char* hName = ModelTransformGizmo::HandleToDisplayName(gizmo.hoveredHandle);
            const char* act = (gizmo.mode == ModelGizmoMode::Rotate) ? "無限段階回転" : "平行移動";
            ImGui::TextColored(kWarnColor, "対象: %s（左ドラッグで%s）", hName, act);
        }
    }
    ImGui::End();
}

void DrawModelInfoSection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("モデル情報・配置範囲", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    ImGui::Text("ファイル: %s", session.GetModelFileName().c_str());

    if (!session.IsEditingExistingBlock()) {
        ImGuiWidgets::InputUtf8String("表示名", session.DisplayName(), "ブロック表示名");
    }
    else {
        ImGui::Text("対象ブロック: %s", session.GetDisplayName().c_str());
    }

    const auto& model = session.GetModel();
    if (!model) {
        return;
    }

    ImGui::Text("三角形数: %zu", model->totalTriangles);
    if (!model->hasBounds) {
        return;
    }

    const Vec3 srcSize = model->boundsMax - model->boundsMin;
    ImGui::TextDisabled("元サイズ: %.3f x %.3f x %.3f", srcSize.x, srcSize.y, srcSize.z);

    Vec3 tMin{}, tMax{};
    if (!session.GetCachedTransformedBounds(tMin, tMax)) {
        return;
    }
    const Vec3 tSize = tMax - tMin;
    ImGui::Text("配置後サイズ: %.2f x %.2f x %.2f (ブロック比)", tSize.x, tSize.y, tSize.z);

    const BlockFootprint fp = session.GetFootprint().Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;
    const bool overflows =
        tMin.x < -hx - 0.005f || tMax.x > hx + 0.005f ||
        tMin.y < -hy - 0.005f || tMax.y > hy + 0.005f ||
        tMin.z < -hz - 0.005f || tMax.z > hz + 0.005f;
    const std::string fpText = FormatFootprint(fp);
    if (overflows) {
        ImGui::TextColored(kWarnColor, "%s 枠からはみ出しています", fpText.c_str());
    }
    else {
        ImGui::TextDisabled("%s 枠内に収まっています", fpText.c_str());
    }
    ImGui::TextDisabled("X[%.2f..%.2f] Y[%.2f..%.2f] Z[%.2f..%.2f]",
        tMin.x, tMax.x, tMin.y, tMax.y, tMin.z, tMax.z);
}

void DrawFootprintSection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("占有ブロックサイズ (X x Y x Z)", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    static bool autoRefitOnResize = true;
    const BlockFootprint cur = session.GetFootprint().Sanitized();
    int dims[3] = { cur.x, cur.y, cur.z };
    if (ImGui::InputInt3("幅X / 高さY / 奥行Z", dims)) {
        const BlockFootprint next{
            static_cast<uint16_t>(std::clamp(dims[0], 1, 64)),
            static_cast<uint16_t>(std::clamp(dims[1], 1, 64)),
            static_cast<uint16_t>(std::clamp(dims[2], 1, 64))
        };
        session.SetFootprint(next, autoRefitOnResize);
    }
    ImGui::Checkbox("サイズ変更時に枠へ自動フィット", &autoRefitOnResize);

    static constexpr BlockFootprint kFpPresets[] = {
        { 1, 1, 1 }, { 1, 2, 1 }, { 2, 1, 2 },
        { 2, 2, 2 }, { 2, 2, 4 }, { 4, 4, 4 }
    };
    static constexpr const char* kFpLabels[] = {
        "1x1x1", "1x2x1", "2x1x2", "2x2x2", "2x2x4", "4x4x4"
    };
    const float fpBtnW = ImGuiWidgets::CalcGridButtonWidth(3);
    for (int i = 0; i < 6; ++i) {
        if (i > 0 && i != 3) ImGui::SameLine();
        const bool selected = (cur == kFpPresets[i]);
        if (ImGuiWidgets::DrawHighlightButton(kFpLabels[i], selected, kGizmoActiveColor, ImVec2(fpBtnW, 0.0f))) {
            session.SetFootprint(kFpPresets[i], autoRefitOnResize);
        }
    }
}

void DrawQuickFitSection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("自動フィット・プリセット", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    if (ImGui::Button("枠サイズにフィット（底面接地）", ImVec2(-1.0f, 0.0f))) {
        session.ApplyAutoFit(true, 1.0f);
    }
    if (ImGui::Button("枠サイズにフィット（中央）", ImVec2(-1.0f, 0.0f))) {
        session.ApplyAutoFit(false, 1.0f);
    }
    if (ImGui::Button("原寸・原点にリセット", ImVec2(-1.0f, 0.0f))) {
        session.ResetToOriginal();
    }
}

void DrawScaleSection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("サイズ（スケール）", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    auto& t = session.Transform();
    if (ImGui::Checkbox("縦横比を固定 (Uniform)", &t.uniformScale) && t.uniformScale) {
        t.scaleY = t.scaleX;
        t.scaleZ = t.scaleX;
    }

    if (t.uniformScale) {
        const float speed = std::max(0.001f, t.scaleX * 0.02f);
        if (ImGui::DragFloat("倍率", &t.scaleX, speed, 0.0001f, 1000.0f, "%.4f")) {
            t.scaleX = std::clamp(t.scaleX, 0.0001f, 1000.0f);
            t.scaleY = t.scaleX;
            t.scaleZ = t.scaleX;
        }
    }
    else {
        float sc[3] = { t.scaleX, t.scaleY, t.scaleZ };
        const float maxS = std::max({ sc[0], sc[1], sc[2], 0.05f });
        if (ImGui::DragFloat3("倍率 XYZ", sc, maxS * 0.02f, 0.0001f, 1000.0f, "%.4f")) {
            t.scaleX = std::clamp(sc[0], 0.0001f, 1000.0f);
            t.scaleY = std::clamp(sc[1], 0.0001f, 1000.0f);
            t.scaleZ = std::clamp(sc[2], 0.0001f, 1000.0f);
        }
    }

    ImGui::TextDisabled("最大辺をブロック長に合わせる:");
    static constexpr float kPresets[] = { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 8.0f };
    static constexpr const char* kPresetLabels[] = {
        "0.5ブロック", "1ブロック", "2ブロック", "3ブロック", "4ブロック", "8ブロック"
    };
    const float presetBtnW = ImGuiWidgets::CalcGridButtonWidth(3);
    for (int i = 0; i < 6; ++i) {
        if (i > 0 && i != 3) {
            ImGui::SameLine();
        }
        if (ImGui::Button(kPresetLabels[i], ImVec2(presetBtnW, 0.0f))) {
            session.FitMaxDimensionTo(kPresets[i]);
        }
    }
}

void DrawPositionSection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("枠内の位置", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    auto& t = session.Transform();
    float off[3] = { t.offsetX, t.offsetY, t.offsetZ };
    if (ImGui::DragFloat3("オフセット XYZ", off, 0.005f, -64.0f, 64.0f, "%.3f")) {
        t.offsetX = off[0];
        t.offsetY = off[1];
        t.offsetZ = off[2];
    }
    if (ImGui::SmallButton("位置を原点 (0,0,0) に戻す")) {
        t.offsetX = 0.0f;
        t.offsetY = 0.0f;
        t.offsetZ = 0.0f;
    }

    ImGui::TextDisabled("高さ合わせ (Y):");
    const float alignBtnW = ImGuiWidgets::CalcGridButtonWidth(3);
    if (ImGui::Button("底面合わせ", ImVec2(alignBtnW, 0.0f))) {
        session.AlignToSlot(ModelPlacement::kAlignKeep, -1, ModelPlacement::kAlignKeep);
    }
    ImGui::SameLine();
    if (ImGui::Button("Y中央", ImVec2(alignBtnW, 0.0f))) {
        session.AlignToSlot(ModelPlacement::kAlignKeep, 0, ModelPlacement::kAlignKeep);
    }
    ImGui::SameLine();
    if (ImGui::Button("上面合わせ", ImVec2(alignBtnW, 0.0f))) {
        session.AlignToSlot(ModelPlacement::kAlignKeep, 1, ModelPlacement::kAlignKeep);
    }

    ImGui::TextDisabled("水平配置スナップ (XZ: 上=正面+Z):");
    const char* labels[3][3] = {
        { "左正面", "正面", "右正面" },
        { "左",     "中央", "右"     },
        { "左背面", "背面", "右背面" }
    };
    const int zSlots[3] = { 1, 0, -1 };
    const int xSlots[3] = { -1, 0, 1 };
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            if (col > 0) {
                ImGui::SameLine();
            }
            if (ImGui::Button(labels[row][col], ImVec2(alignBtnW, 0.0f))) {
                session.AlignToSlot(xSlots[col], ModelPlacement::kAlignKeep, zSlots[row]);
            }
        }
    }
}

void DrawRotationSection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("初期向き（無限段階回転）", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    auto& t = session.Transform();
    auto drawAxisRow = [&](const char* axisName, float& deg) {
        ImGui::PushID(axisName);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s:", axisName);
        ImGui::SameLine(ImGui::CalcTextSize("X:").x + ImGui::GetStyle().ItemSpacing.x + ImGuiWidgets::Scaled(8.0f));
        if (ImGui::SmallButton("-90°")) {
            deg -= 90.0f;
            t = ModelPlacement::Sanitize(t);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("+90°")) {
            deg += 90.0f;
            t = ModelPlacement::Sanitize(t);
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::DragFloat("##deg", &deg, 0.25f, -180.0f, 180.0f, "%.2f°")) {
            t = ModelPlacement::Sanitize(t);
        }
        ImGui::PopID();
    };

    drawAxisRow("X", t.rotDegX);
    drawAxisRow("Y", t.rotDegY);
    drawAxisRow("Z", t.rotDegZ);
    if (ImGui::SmallButton("回転を0°に戻す")) {
        t.rotDegX = 0.0f;
        t.rotDegY = 0.0f;
        t.rotDegZ = 0.0f;
    }
}

void DrawPreviewDisplaySection(ModelImportSession& session) {
    if (!ImGui::CollapsingHeader("プレビュー表示")) {
        return;
    }
    ImGui::Checkbox("占有ブロック基準枠を表示", &session.ShowBlockBox());
    ImGui::Checkbox("底面グリッド (0.25刻み)", &session.ShowSubGrid());
    ImGui::Checkbox("隣接ブロック比較枠", &session.ShowAdjacentGuides());
    ImGui::Checkbox("XYZ軸・正面(+Z)矢印", &session.ShowAxesAndFront());
    ImGui::Checkbox("モデル境界枠 (AABB)", &session.ShowModelBounds());
    ImGui::SliderFloat("明るさ", &session.AmbientBrightness(), 0.2f, 1.0f, "%.2f");
    if (ImGui::SmallButton("カメラ視点をリセット (R)")) {
        session.ResetCamera();
    }
}

} // namespace

void Render(
    ModelImportSession& session,
    int screenWidth,
    int screenHeight,
    const ModelImportUICallbacks& callbacks,
    float topOffsetY) {

    if (!session.IsActive()) {
        return;
    }

    RenderPreviewHud(session, topOffsetY);

    const char* panelTitle = session.IsEditingExistingBlock()
        ? "モデル配置設定"
        : "3Dモデル読込設定";
    ImGuiWidgets::DrawRightToolsPanel(panelTitle, screenWidth, screenHeight, topOffsetY, [&]() {
        const char* confirmLabel = session.IsEditingExistingBlock()
            ? "変更を適用"
            : "この設定で登録";
        const float actionW = ImGuiWidgets::CalcGridButtonWidth(2);
        const float actionH = ImGui::GetFrameHeight() + ImGuiWidgets::Scaled(6.0f);
        if (ImGuiWidgets::DrawHighlightButton(confirmLabel, true, kConfirmBtnColor, ImVec2(actionW, actionH))) {
            if (callbacks.onConfirm) {
                callbacks.onConfirm();
            }
            return;
        }
        ImGui::SameLine();
        if (ImGuiWidgets::DrawHighlightButton("キャンセル", true, kCancelBtnColor, ImVec2(actionW, actionH))) {
            if (callbacks.onCancel) {
                callbacks.onCancel();
            }
            return;
        }

        ImGui::Separator();
        ImGui::TextDisabled("3Dギズモ（無限段階）:");
        DrawGizmoModeButtons(session, ImGuiWidgets::CalcGridButtonWidth(3), "PanelGizmo");
        ImGui::Separator();
        DrawModelInfoSection(session);
        DrawFootprintSection(session);
        DrawQuickFitSection(session);
        DrawScaleSection(session);
        DrawPositionSection(session);
        DrawRotationSection(session);
        DrawPreviewDisplaySection(session);
    });
}

} // namespace ModelImportUI
} // namespace Core3D
