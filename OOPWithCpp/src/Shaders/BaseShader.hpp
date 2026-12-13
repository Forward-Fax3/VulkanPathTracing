#pragma once
#include "GPUBuffers.hpp"
#include "BaseTLAS.hpp"

#include "NRD.h"
#include "NRDDescs.h"

#include <string>
#include <vector>
#include <span>
#include <memory>
#include <optional>
#include <utility>


namespace OWC::Graphics
{
	enum class ShaderType : u8
	{
		Vertex = 1<<0,
		Fragment = 1<<1,
		Compute = 1<<2,

		// ray tracing
		RayGen = 1<<3,
		RayAnyHit = 1<<4,
		RayClosestHit = 1<<5,
		RayIntersect = 1<<6,
		RayMiss = 1<<7,
	};

	constexpr auto operator<=>(ShaderType lhs, ShaderType rhs)
	{
		return std::to_underlying(lhs) <=> std::to_underlying(rhs);
	}

	constexpr ShaderType operator|(ShaderType lhs, ShaderType rhs)
	{
		return static_cast<ShaderType>(std::to_underlying(lhs) | std::to_underlying(rhs));
	}

	constexpr ShaderType operator&(ShaderType lhs, ShaderType rhs)
	{
		return static_cast<ShaderType>(std::to_underlying(lhs) & std::to_underlying(rhs));
	}

	enum class VertexInputRate : u8
	{
		Vertex = 0,
		Instance = 1
	};

	struct VertexBindings
	{
		u64 stride;
		u32 binding;
		VertexInputRate inputRate;
	};

	struct VertexAttributes
	{
		Format format;
		u32 location;
		u32 binding;
		u32 offset;
	};

	enum class DescriptorType : u8
	{
		UniformBuffer,
		Sampler,
		CombinedImageSampler,
		StorageBuffer,
		StorageImage,
		TLAS,
		SampledImage
	};

	struct BindingDescription
	{
		u32 descriptorCount;
		u32 binding;
		DescriptorType descriptorType;
		ShaderType stageFlags;
	};

	struct ShaderData
	{
		enum class ShaderLanguage : u8
		{ // for now only SPIR-V is supported
//			GLSL,
//			HLSL,
//			Slang,
			SPIRV,

			SPV = SPIRV
		};

		OWC_FORCE_INLINE std::string ShaderTypeToString() const
		{
			switch (type)
			{
			using enum OWC::Graphics::ShaderType;
			case Vertex:
				return "Vertex";
			case Fragment:
				return "Fragment";
			case Compute:
				return "Compute";
			case RayGen:
				return "RayGen";
			case RayAnyHit:
				return "RayAnyHit";
			case RayClosestHit:
				return "RayClosestHit";
			case RayIntersect:
				return "RayIntersect";
			case RayMiss:
				return "RayMiss";
			default:
				return "Unknown";
			}
		}

//		std::string source;
		std::span<const u32> bytecode; // for SPIR-V
		
		ShaderType type;
		ShaderLanguage language;
		std::span<const BindingDescription> descriptorType;

		std::string_view entryPoint; // optional, if left empty "main" will be assumed
	};

	enum class CompareOp : u8
	{
		Never,
		Less,
		Equal,
		LessOrEqual,
		Greater,
		NotEqual,
		GreaterOrEqual,
		Always,
	};

	struct ColourAttachmentDescription
	{
		Format format = Format::Undefined;
		bool blendEnabled = false; // standard alpha blending (src alpha, one minus src alpha)
	};

	struct DepthAttachmentDescription
	{
		Format format = Format::D32_SFloat;
		CompareOp compareOp = CompareOp::Greater; // reverse-Z
		bool depthWrite = true;
	};

	struct PipelineAttachments
	{
		// Must match, in order, the formats of the attachments the pass is begun with.
		// Empty: a single swapchain-format attachment with alpha blending (the original behaviour).
		std::span<const ColourAttachmentDescription> colourAttachments = {};
		std::optional<DepthAttachmentDescription> depthAttachment = std::nullopt;
	};

	class BaseShader
	{
	public:
		BaseShader() = default;
		virtual ~BaseShader() = default;
		BaseShader(BaseShader&) = default;
		BaseShader& operator=(const BaseShader&) = default;
		BaseShader(BaseShader&&) noexcept = default;
		BaseShader& operator=(BaseShader&&) noexcept = default;

		virtual void BindUniform(u32 binding, const std::shared_ptr<UniformBuffer>& uniformBuffer) = 0;
		virtual void BindTexture(u32 binding, const std::shared_ptr<TextureImage>& textureBuffer, DescriptorType descriptorType) = 0;
		void BindDynamicTexture(const u32 binding, const std::shared_ptr<DynamicTextureBuffer>& dTextureBuffer, const DescriptorType descriptorType, const i32 frameOffset = 0) { BindDynamicTextureImpl(binding, dTextureBuffer, descriptorType, frameOffset); }
		virtual void BindSampler2D(u32 binding, const std::shared_ptr<TextureArraySampler>& sampler) = 0;
		virtual void BindTextureArray(u32 binding, const std::shared_ptr<TextureArray>& textureArray) = 0;

		virtual void BindTLAS(u32 binding, const std::shared_ptr<BaseTLAS>& tlasBuffer) = 0;

		static std::unique_ptr<BaseShader> CreateShader(const std::span<const ShaderData>& shaderDatas, const std::span<const VertexBindings>& vertexBindings = {}, const std::span<const VertexAttributes>& vertexAttributes = {}, const PipelineAttachments& attachments = {});
		static std::unique_ptr<BaseShader> CreateRTShader(const std::span<const ShaderData>& shaderDatas);

	private:
		virtual void BindDynamicTextureImpl(u32 binding, const std::shared_ptr<DynamicTextureBuffer>& dTextureBuffer, DescriptorType descriptorType, i32 frameOffset) = 0;
	};
}
