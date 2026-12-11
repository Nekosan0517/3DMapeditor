#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/ModelCache.h"
#include "core3d/ModelData.h"
#include "core3d/ModelPlacement.h"
#include "core3d/ModelTransformGizmo.h"
#include <memory>
#include <string>

namespace Core3D {

// Interactive 3D preview session for configuring a 3D model's position, size, and initial rotation
// inside a single unit block [-0.5, +0.5]^3 before registering or updating it.
class ModelImportSession {
public:
    ModelImportSession();

    bool OpenForNewModel(
        const std::string& filePath,
        ModelCache& modelCache,
        std::string* outError = nullptr);

    bool OpenForExistingBlock(
        const BlockDefinition& def,
        ModelCache& modelCache,
        std::string* outError = nullptr);

    void Close();
    void ResetCamera();
    void SyncInputAfterModal();

    void Update(bool allowMouseInput, bool allowKeyboardInput);
    void RenderScene() const;

    // Placement helpers
    void ApplyAutoFit(bool alignBottom, float targetExtentRatio = 1.0f);
    void FitMaxDimensionTo(float targetExtent);
    void ResetToOriginal();
    void AlignToSlot(int slotX, int slotY, int slotZ);

    BlockFootprint GetFootprint() const noexcept { return m_footprint; }
    void SetFootprint(BlockFootprint footprint, bool autoRefit = false);

    // State accessors
    bool IsActive() const noexcept { return m_active; }
    bool IsEditingExistingBlock() const noexcept { return !m_editingBlockId.empty(); }
    bool ConsumeCancelRequest() noexcept {
        const bool req = m_cancelRequested;
        m_cancelRequested = false;
        return req;
    }

    const std::string& GetModelPath() const noexcept { return m_modelPath; }
    const std::string& GetModelFileName() const noexcept { return m_modelFileName; }
    const std::string& GetEditingBlockId() const noexcept { return m_editingBlockId; }
    BlockSourceKind GetSourceKind() const noexcept { return m_sourceKind; }
    std::string& DisplayName() noexcept { return m_displayName; }
    const std::string& GetDisplayName() const noexcept { return m_displayName; }
    const std::shared_ptr<const ModelData3D>& GetModel() const noexcept { return m_model; }

    ModelPlacementTransform& Transform() noexcept { return m_transform; }
    const ModelPlacementTransform& GetTransform() const noexcept { return m_transform; }

    // Returns cached local matrix and transformed bounds (recomputed only when transform changes).
    const MATRIX& GetCachedLocalMatrix() const;
    bool GetCachedTransformedBounds(VECTOR& outMin, VECTOR& outMax) const;

    bool& ShowBlockBox() noexcept { return m_showBlockBox; }
    bool& ShowSubGrid() noexcept { return m_showSubGrid; }
    bool& ShowAdjacentGuides() noexcept { return m_showAdjacentGuides; }
    bool& ShowAxesAndFront() noexcept { return m_showAxesAndFront; }
    bool& ShowModelBounds() noexcept { return m_showModelBounds; }
    float& AmbientBrightness() noexcept { return m_ambientBrightness; }

    ModelGizmoMode GetGizmoMode() const noexcept { return m_gizmo.mode; }
    void SetGizmoMode(ModelGizmoMode mode);
    const ModelTransformGizmoState& GetGizmoState() const noexcept { return m_gizmo; }
    bool IsGizmoDragging() const noexcept { return m_gizmo.isDragging; }

private:
    void SyncTransformCache() const;
    VECTOR ComputeGizmoPivot() const;
    float ComputeCurrentGizmoScale() const;
    VECTOR GetModelSourceCenter() const;

    bool m_active = false;
    std::string m_modelPath;
    std::string m_modelFileName;
    std::string m_displayName;
    std::string m_editingBlockId;
    BlockSourceKind m_sourceKind = BlockSourceKind::ExternalModel;
    std::shared_ptr<const ModelData3D> m_model;
    BlockFootprint m_footprint{};
    ModelPlacementTransform m_transform{};
    Camera3D m_camera;

    mutable bool m_transformCacheValid = false;
    mutable ModelPlacementTransform m_cachedTransform{};
    mutable MATRIX m_cachedLocalMatrix = MGetIdent();
    mutable VECTOR m_cachedBoundsMin{};
    mutable VECTOR m_cachedBoundsMax{};

    bool m_showBlockBox = true;
    bool m_showSubGrid = true;
    bool m_showAdjacentGuides = true;
    bool m_showAxesAndFront = true;
    bool m_showModelBounds = false;
    float m_ambientBrightness = 0.65f;

    ModelTransformGizmoState m_gizmo{};
    float m_dragGizmoScale = 0.8f;

    bool m_prevLeftMouseDown = false;
    bool m_prevRightMouseDown = false;
    bool m_prevEscapeDown = false;
    bool m_prevRDown = false;
    bool m_prevWDown = false;
    bool m_prevEDown = false;
    bool m_prevQDown = false;
    bool m_cancelRequested = false;
};

} // namespace Core3D

