//
// Created by Cat God on 11/08/2026.
//

#pragma once
#include "Core.hpp"
#include "BaseGPUScene.hpp"
#include "GLTFLoader.hpp"


namespace OWC
{
    class EXTMeshGPUInstancingExample : public BaseGPUScene
    {
    public:
        EXTMeshGPUInstancingExample();
        ~EXTMeshGPUInstancingExample() override = default;

        [[nodiscard]] OWC_FORCE_INLINE std::shared_ptr<BaseTLAS>& GetTLAS() override { return m_EXTMeshGPUInstancingLoader.GetTLAS(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceMegaBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetDeviceMegaBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceMegaBuffer() const override { return m_EXTMeshGPUInstancingLoader.GetDeviceMegaBuffer(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceDrawDataBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetDrawDataBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceVertexPositionsBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetVertexPositionsBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceVertexDataBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetVertexDataBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceGeometryBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetDeviceGeometryBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceMaterialBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetDeviceMaterialBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceLightBufferPtr() const override { return m_EXTMeshGPUInstancingLoader.GetLightBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE u32 GetNumberOfLights() const override { return m_EXTMeshGPUInstancingLoader.GetNumberOfLights(); }
        [[nodiscard]] OWC_FORCE_INLINE std::optional<std::pair<u32, Vec3p>> GetSelectedSunLightIndex() const override { return m_EXTMeshGPUInstancingLoader.GetSelectedSunLightIndex(); }

        [[nodiscard]] OWC_FORCE_INLINE uSize GetIndexBufferOffsetInU32() const override { return m_EXTMeshGPUInstancingLoader.GetIndexBufferOffsetInU32(); };

        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceIndirectBuffer() const override { return m_EXTMeshGPUInstancingLoader.GetIndirectBuffer(); }
        [[nodiscard]] u32 GetOpaqueDrawCount() const override { return m_EXTMeshGPUInstancingLoader.GetOpaqueDrawCount(); }
        [[nodiscard]] u32 GetAlphaTestedDrawCount() const override { return m_EXTMeshGPUInstancingLoader.GetAlphaTestedDrawCount(); }

        [[nodiscard]] OWC_FORCE_INLINE bool GetNeedScreenRefresh() const override { return m_EXTMeshGPUInstancingLoader.GetNeedScreenRefresh(); }

    private:
        GLTFLoader m_EXTMeshGPUInstancingLoader;
    };
} // OWC
