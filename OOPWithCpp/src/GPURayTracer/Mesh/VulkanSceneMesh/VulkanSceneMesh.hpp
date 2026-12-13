//
// Created by forwardfax3 on 21/04/2026.
//

#pragma once
#include "SceneMesh.hpp"
#include "VulkanBuffers.hpp"

#include <tiny_gltf_v3.h>


namespace OWC
{
    class VulkanSceneMesh : public SceneMesh
    {
    public:
        VulkanSceneMesh() = delete;
        explicit VulkanSceneMesh(const tg3_model& model, i32 meshIndex, u32 customInstancesIndex, u32 indexedIndirectDrawsIndex, const std::unordered_map<uSize, uSize>& gltfBufferPosToIndicesOffset, uSize verticesPosOffset, const std::shared_ptr<Graphics::GeneralBuffer>& GPUBuffer, std::vector<GPUData>& GPUData, std::vector<Vec3p>& verticesPos, std::vector<VertexData>& verticesData);
        explicit VulkanSceneMesh(const aiScene& scene, const std::unordered_map<aiFace*, u64>& assimpFacePtrToGPUOffset, u32 meshIndex, uSize vertexPosOffset, u32 customInstancesIndex, u32 indexedIndirectDrawsIndex, const std::shared_ptr<Graphics::GeneralBuffer>& GPUBuffer, std::vector<GPUData>& GPUData, std::vector<Vec3p>& verticesPos, std::vector<VertexData>& verticesData);
        ~VulkanSceneMesh() override = default;

        VulkanSceneMesh(const VulkanSceneMesh&) = delete;
        VulkanSceneMesh(VulkanSceneMesh&&) = delete;
        VulkanSceneMesh& operator=(const VulkanSceneMesh&) = delete;
        VulkanSceneMesh& operator=(VulkanSceneMesh&&) = delete;

        [[nodiscard]] std::span<const std::byte> GetDrawIndexedIndirectCommands() const noexcept override { return std::as_bytes(std::span(m_DrawIndexedIndirectCommands)); }
        [[nodiscard]] std::span<const u32> GetCommandGeometryIndices() const noexcept override { return m_DrawGeometryIndices; }
        [[nodiscard]] std::span<const u8> GetCommandIsOpaque() const noexcept override { return m_DrawIsOpaque; }

        void AddIndexedIndirectDraw(u32 numOfPrimitives, u32 indexedIndirectDrawsIndex) override;

        [[nodiscard]] OWC_FORCE_INLINE u32 GetCustomInstanceIndex() const noexcept { return m_CustomInstanceIndex; }
        [[nodiscard]] OWC_FORCE_INLINE std::span<const vk::AccelerationStructureGeometryKHR> GetGeometries() const noexcept { return m_Geometries; }
        [[nodiscard]] OWC_FORCE_INLINE std::span<const u32> GetPrimitiveCount() const noexcept { return m_PrimitiveCount; }
        [[nodiscard]] OWC_FORCE_INLINE std::span<const vk::AccelerationStructureBuildRangeInfoKHR> GetBuildRanges() const noexcept { return m_BuildRanges; }
        [[nodiscard]] OWC_FORCE_INLINE std::span<const vk::AccelerationStructureGeometryTrianglesDataKHR> GetTriangles() const noexcept { return m_Triangles; }

    private:
        std::vector<vk::AccelerationStructureGeometryKHR> m_Geometries{};
        std::vector<u32> m_PrimitiveCount{};
        std::vector<vk::AccelerationStructureBuildRangeInfoKHR> m_BuildRanges{};
        std::vector<vk::AccelerationStructureGeometryTrianglesDataKHR> m_Triangles{};
        std::vector<vk::DrawIndexedIndirectCommand> m_DrawIndexedIndirectCommands{};
        std::vector<u32> m_DrawGeometryIndices{};
        std::vector<u8> m_DrawIsOpaque{}; // parallel to m_DrawGeometryIndices
        u32 m_CustomInstanceIndex = 0;
    };
} // OWC
