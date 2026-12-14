//
// Created by Cat God on 11/08/2026.
//

#pragma once
#include "BaseGPUScene.hpp"
#include "GLTFLoader.hpp"


namespace OWC
{
    class SponzaPalace : public BaseGPUScene
    {
    public:
        SponzaPalace();
        ~SponzaPalace() override = default;

        [[nodiscard]] OWC_FORCE_INLINE std::shared_ptr<BaseTLAS>& GetTLAS() override { return m_SponzaPalaceLoader.GetTLAS(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceMegaBufferPtr() const override { return m_SponzaPalaceLoader.GetDeviceMegaBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceMegaBuffer() const override { return m_SponzaPalaceLoader.GetDeviceMegaBuffer(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceVertexPositionsBufferPtr() const override { return m_SponzaPalaceLoader.GetVertexPositionsBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceVertexDataBufferPtr() const override { return m_SponzaPalaceLoader.GetVertexDataBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceDrawDataBufferPtr() const override { return m_SponzaPalaceLoader.GetDrawDataBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceGeometryBufferPtr() const override { return m_SponzaPalaceLoader.GetDeviceGeometryBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceMaterialBufferPtr() const override { return m_SponzaPalaceLoader.GetDeviceMaterialBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE uSize GetDeviceLightBufferPtr() const override { return m_SponzaPalaceLoader.GetLightBufferPtr(); }
        [[nodiscard]] OWC_FORCE_INLINE u32 GetNumberOfLights() const override { return m_SponzaPalaceLoader.GetNumberOfLights(); }
        [[nodiscard]] OWC_FORCE_INLINE std::optional<std::pair<u32, Vec3p>> GetSelectedSunLightIndex() const override { return m_SponzaPalaceLoader.GetSelectedSunLightIndex(); }

        [[nodiscard]] OWC_FORCE_INLINE uSize GetIndexBufferOffsetInU32() const override { return m_SponzaPalaceLoader.GetIndexBufferOffsetInU32(); };

        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceIndirectBuffer() const override { return m_SponzaPalaceLoader.GetIndirectBuffer(); }
        [[nodiscard]] u32 GetOpaqueDrawCount() const override { return m_SponzaPalaceLoader.GetOpaqueDrawCount(); }
        [[nodiscard]] u32 GetAlphaTestedDrawCount() const override { return m_SponzaPalaceLoader.GetAlphaTestedDrawCount(); }

        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArraySampler>& GetTextureArraySampler() const override { return m_SponzaPalaceLoader.GetTextureArraySampler(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArray>& GetColourTextureArray() const override { return m_SponzaPalaceLoader.GetColourTextureArray(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArray>& GetNormalTextureArray() const override { return m_SponzaPalaceLoader.GetNormalTextureArray(); }
        [[nodiscard]] OWC_FORCE_INLINE const std::shared_ptr<Graphics::TextureArray>& GetMetallicRoughnessTextureArray() const override { return m_SponzaPalaceLoader.GetMetallicRoughnessTextureArray(); }

        [[nodiscard]] OWC_FORCE_INLINE bool GetNeedScreenRefresh() const override { return m_SponzaPalaceLoader.GetNeedScreenRefresh(); }

    private:
        GLTFLoader m_SponzaPalaceLoader;
    };
} // OWC
