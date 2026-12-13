#include "BaseShader.hpp"
#include "VulkanShader.hpp"


namespace OWC::Graphics
{
	std::unique_ptr<BaseShader> BaseShader::CreateShader(const std::span<const ShaderData>& shaderDatas, const std::span<const VertexBindings>& vertexBindings, const std::span<const VertexAttributes>& vertexAttributes, const PipelineAttachments& attachments)
	{
		// setup so that in future other graphics APIs can be supported
		return std::make_unique<VulkanShader>(shaderDatas, vertexBindings, vertexAttributes, attachments);
	}

	std::unique_ptr<BaseShader> BaseShader::CreateRTShader(const std::span<const ShaderData>& shaderDatas)
	{
		return std::make_unique<VulkanRayTracingShader>(shaderDatas);
	}
}
