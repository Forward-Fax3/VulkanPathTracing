//
// Created by forwardfax3 on 17/04/2026.
//

#pragma once
#include <memory>
#include <map>

#include "SceneMesh.hpp"
#include "BaseTLAS.hpp"
#include "GPUBuffers.hpp"

#include "GLTFLayer.hpp"


namespace OWC
{
    class GLTFLoader
    {
    public:
        GLTFLoader() = delete;
        GLTFLoader(std::string_view gltfFilePath, std::string_view layerName);
        ~GLTFLoader();
        GLTFLoader(GLTFLoader&) = delete;
        GLTFLoader& operator=(GLTFLoader&) = delete;
        GLTFLoader(GLTFLoader&&) noexcept = delete;
        GLTFLoader& operator=(GLTFLoader&&) noexcept = delete;

        [[nodiscard]] std::shared_ptr<BaseTLAS>& GetTLAS() { return m_TLAS; }
        [[nodiscard]] uSize GetDeviceMegaBufferPtr() const { return m_GPUBuffer->GetDeviceBufferPtr(); }
        [[nodiscard]] const std::shared_ptr<Graphics::GeneralBuffer>& GetDeviceMegaBuffer() const { return m_GPUBuffer; }
        [[nodiscard]] uSize GetDrawDataBufferPtr() const { return m_DrawDataBuffer->GetDeviceBufferPtr(); }
        [[nodiscard]] uSize GetVertexPositionsBufferPtr() const { return m_GPUBuffer->GetDeviceBufferPtr() + m_VertexPositionsBufferOffset; }
        [[nodiscard]] uSize GetVertexDataBufferPtr() const { return m_GPUBuffer->GetDeviceBufferPtr() + m_VertexBufferOffset; }
        [[nodiscard]] uSize GetDeviceGeometryBufferPtr() const { return m_GPUBuffer->GetDeviceBufferPtr() + m_GeometryBufferOffset; }
        [[nodiscard]] uSize GetDeviceMaterialBufferPtr() const { return m_GPUBuffer->GetDeviceBufferPtr() + m_MaterialBufferOffset; }
        [[nodiscard]] uSize GetLightBufferPtr() const { return m_GPUBuffer->GetDeviceBufferPtr() + m_LightBufferOffset; }
        [[nodiscard]] u32 GetNumberOfLights() const { return m_NumberOfLights; }
        [[nodiscard]] std::optional<std::pair<u32, Vec3p>> GetSelectedSunLightIndex() const { return m_SelectedSunLightIndex; }

        // function purposefully not static in case of a future implementation where the value is not known at compile time
        [[nodiscard]] uSize GetIndexBufferOffsetInU32() const { return 0; } // NOLINT(readability-convert-member-functions-to-static)

        [[nodiscard]] const std::shared_ptr<Graphics::GeneralBuffer>& GetIndirectBuffer() const { return m_IndirectBuffer; }
        [[nodiscard]] u32 GetOpaqueDrawCount() const { return m_OpaqueDrawCount; }
        [[nodiscard]] u32 GetAlphaTestedDrawCount() const { return m_NumberOfDraws - m_OpaqueDrawCount; }

        [[nodiscard]] const std::shared_ptr<Graphics::TextureArraySampler>& GetTextureArraySampler() const { return m_TextureArraySampler; }
        [[nodiscard]] const std::shared_ptr<Graphics::TextureArray>& GetColourTextureArray() const { return m_ColourTextureArray; }
        [[nodiscard]] const std::shared_ptr<Graphics::TextureArray>& GetNormalTextureArray() const { return m_NormalTextureArray; }
        [[nodiscard]] const std::shared_ptr<Graphics::TextureArray>& GetMetallicRoughnessTextureArray() const { return m_MetallicRoughnessTextureArray; }
        [[nodiscard]] const std::shared_ptr<Graphics::TextureArray>& GetEmissiveTextureArray() const { return m_EmissiveTextureArray; }

        [[nodiscard]] bool GetNeedScreenRefresh() const { return m_Layer->GetNeedScreenRefresh(); }

    private:
        void IterateThroughNodes(const tg3_model& model, u32 nodeIndex, const std::unordered_map<uSize, uSize>& gltfBufferPosToIndicesOffset, uSize verticesBufferOffset, Mat4 parentTransform, u32& customInstancesIndex, std::vector<GPUData>& gpuData, std::vector<Vec3p>& verticesPos, std::vector<VertexData>& verticesData, std::vector<GPULightData>& lightData, std::map<u32, std::unique_ptr<SceneMesh>>& meshes, std::vector<std::pair<Mat4, u32>>& meshIndexes, bool& directionalSunlightChosen);
        static void FindNumberOfLightsInScene(const tg3_model& model, u32 nodeIndex, u32& numberOfLights);

    private:
        std::shared_ptr<BaseTLAS> m_TLAS;
        std::shared_ptr<Graphics::GeneralBuffer> m_GPUBuffer;
        std::shared_ptr<Graphics::GeneralBuffer> m_IndirectBuffer;
        std::shared_ptr<Graphics::GeneralBuffer> m_DrawDataBuffer;
        std::shared_ptr<GLTFLayer> m_Layer;
        std::shared_ptr<Graphics::TextureArraySampler> m_TextureArraySampler;
        std::shared_ptr<Graphics::TextureArray> m_ColourTextureArray;
        std::shared_ptr<Graphics::TextureArray> m_NormalTextureArray;
        std::shared_ptr<Graphics::TextureArray> m_MetallicRoughnessTextureArray;
        std::shared_ptr<Graphics::TextureArray> m_EmissiveTextureArray;
        std::optional<std::pair<u32, Vec3p>> m_SelectedSunLightIndex = std::nullopt;
        uSize m_VertexPositionsBufferOffset = 0;
        uSize m_VertexBufferOffset = 0;
        uSize m_LightBufferOffset = 0;
        uSize m_GeometryBufferOffset = 0;
        uSize m_MaterialBufferOffset = 0;
        u32 m_NumberOfLights = 0;
        u32 m_NumberOfDraws = 0;
        u32 m_OpaqueDrawCount = 0; // commands [0, m_OpaqueDrawCount) are opaque, the rest are alpha-tested
    };
}// OWC
