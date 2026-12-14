//
// Created by Cat God on 11/08/2026.
//

#pragma once
#include "Core.hpp"
#include "BaseGPUScene.hpp"
#include "GLTFLoader.hpp"


namespace OWC
{
    class MeshReuseInstancingExample : public BaseGPUScene
    {
    public:
        MeshReuseInstancingExample();
        ~MeshReuseInstancingExample() override = default;

        [[nodiscard]] OWC_FORCE_INLINE std::shared_ptr<BaseTLAS>& GetTLAS() override { return m_MeshReuseInstancingLoader.GetTLAS(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceMegaBufferPtr() const override { return m_MeshReuseInstancingLoader.GetDeviceMegaBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceMegaBuffer() const override { return m_MeshReuseInstancingLoader.GetDeviceMegaBuffer(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceDrawDataBufferPtr() const override { return m_MeshReuseInstancingLoader.GetDrawDataBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceVertexPositionsBufferPtr() const override { return m_MeshReuseInstancingLoader.GetVertexPositionsBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceVertexDataBufferPtr() const override { return m_MeshReuseInstancingLoader.GetVertexDataBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceGeometryBufferPtr() const override { return m_MeshReuseInstancingLoader.GetDeviceGeometryBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceMaterialBufferPtr() const override { return m_MeshReuseInstancingLoader.GetDeviceMaterialBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceLightBufferPtr() const override { return m_MeshReuseInstancingLoader.GetLightBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE u32 GetNumberOfLights() const override { return m_MeshReuseInstancingLoader.GetNumberOfLights(); }
        [[nodiscard]] OWC_FORCE_INLINE std::optional<std::pair<u32, Vec3p>> GetSelectedSunLightIndex() const override { return m_MeshReuseInstancingLoader.GetSelectedSunLightIndex(); }

        [[nodiscard]] OWC_FORCE_INLINE uSize GetIndexBufferOffsetInU32() const override { return m_MeshReuseInstancingLoader.GetIndexBufferOffsetInU32(); };

        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceIndirectBuffer() const override { return m_MeshReuseInstancingLoader.GetIndirectBuffer(); }
        [[nodiscard]] u32 GetOpaqueDrawCount() const override { return m_MeshReuseInstancingLoader.GetOpaqueDrawCount(); }
        [[nodiscard]] u32 GetAlphaTestedDrawCount() const override { return m_MeshReuseInstancingLoader.GetAlphaTestedDrawCount(); }

        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArraySampler>& GetTextureArraySampler() const override { return m_MeshReuseInstancingLoader.GetTextureArraySampler(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArray>& GetColourTextureArray() const override { return m_MeshReuseInstancingLoader.GetColourTextureArray(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArray>& GetNormalTextureArray() const override { return m_MeshReuseInstancingLoader.GetNormalTextureArray(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArray>& GetMetallicRoughnessTextureArray() const override { return m_MeshReuseInstancingLoader.GetMetallicRoughnessTextureArray(); }

        [[nodiscard]] OWC_FORCE_INLINE bool GetNeedScreenRefresh() const override { return m_MeshReuseInstancingLoader.GetNeedScreenRefresh(); }

    private:
        GLTFLoader m_MeshReuseInstancingLoader;
    };
} // OWC
