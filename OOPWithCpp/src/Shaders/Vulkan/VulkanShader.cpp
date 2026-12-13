#include "Application.hpp"
#include "VulkanCore.hpp"
#include "VulkanShader.hpp"
#include "VulkanBuffers.hpp"
#include "VulkanRendererCore.hpp"
#include "Log.hpp"

#include "VulkanTLAS.hpp"


namespace OWC::Graphics
{
	void VulkanBaseShader::BindUniform(u32 binding, const std::shared_ptr<UniformBuffer>& uniformBuffer)
	{
		const auto vulkanUniformBuffer = std::dynamic_pointer_cast<VulkanUniformBuffer>(uniformBuffer);

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();

		std::vector<vk::WriteDescriptorSet> writeDescriptorSets{};
		writeDescriptorSets.reserve(vulkanUniformBuffer->GetBuffers().size());

		std::vector<vk::DescriptorBufferInfo> descriptorBufferInfos{}; // keep alive until updateDescriptorSets is called
		descriptorBufferInfos.reserve(vulkanUniformBuffer->GetBuffers().size());

		for (uSize i = 0; i < vulkanUniformBuffer->GetBuffers().size(); i++)
		{
			descriptorBufferInfos.emplace_back(
				vulkanUniformBuffer->GetBuffers()[i],
				0,
//				vulkanUniformBuffer->GetBufferSize()
				vk::WholeSize
			);
			Log<LogLevel::Trace>("vulkanUniformBuffer->GetBufferSize(): {}", vulkanUniformBuffer->GetBufferSize());
			writeDescriptorSets.emplace_back(
				GetSpecificDescriptorSet(i),
				binding,
				0,
				1,
				vk::DescriptorType::eUniformBuffer,
				nullptr,
				&descriptorBufferInfos.back()
			);
		}

		device.updateDescriptorSets(writeDescriptorSets, {});
	}

	void VulkanBaseShader::BindTexture(u32 binding, const std::shared_ptr<TextureImage>& textureBuffer, const DescriptorType descriptorType)
	{
		if (descriptorType != DescriptorType::StorageImage && descriptorType != DescriptorType::SampledImage && descriptorType != DescriptorType::CombinedImageSampler)
		{
			Log<LogLevel::Error>("VulkanShader::BindTexture: Invalid descriptor type for texture binding. Expected StorageImage or SampledImage.");
			return;
		}

		const auto vulkanTextureBuffer = std::dynamic_pointer_cast<VulkanStorageImage>(textureBuffer);
		if (!vulkanTextureBuffer)
		{
			Log<LogLevel::Error>("VulkanShader::BindTexture: Invalid VulkanTextureBuffer pointer.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();

		const auto descriptorImageInfo = vk::DescriptorImageInfo()
			.setImageLayout(descriptorType == DescriptorType::StorageImage ? vk::ImageLayout::eGeneral : vk::ImageLayout::eShaderReadOnlyOptimal)
			.setImageView(vulkanTextureBuffer->GetImageView())
			.setSampler(vulkanTextureBuffer->GetSampler());

		std::vector<vk::WriteDescriptorSet> writeDescriptorSets{};
		writeDescriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			writeDescriptorSets.emplace_back(
				GetSpecificDescriptorSet(i),
				binding,
				0,
				1,
				ConvertToVulkanDescriptorType(descriptorType),
				&descriptorImageInfo
			);
		}

		device.updateDescriptorSets(writeDescriptorSets, {});
	}

	void VulkanBaseShader::BindDynamicTextureImpl(u32 binding, const std::shared_ptr<DynamicTextureBuffer>& dTextureBuffer, const DescriptorType descriptorType, const i32 frameOffset)
	{
		if (descriptorType != DescriptorType::StorageImage && descriptorType != DescriptorType::SampledImage && descriptorType != DescriptorType::CombinedImageSampler)
		{
			Log<LogLevel::Error>("VulkanShader::BindTexture: Invalid descriptor type for texture binding. Expected StorageImage or SampledImage.");
			return;
		}

		const auto vulkanDynamicTextureBuffer = std::dynamic_pointer_cast<VulkanDynamicTextureBuffer>(dTextureBuffer);
		if (!vulkanDynamicTextureBuffer)
		{
			Log<LogLevel::Error>("VulkanShader::BindDynamicTexture: Invalid VulkanDynamicTextureBuffer pointer.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();
		std::vector<vk::WriteDescriptorSet> writeDescriptorSets{};
		writeDescriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		std::vector<vk::DescriptorImageInfo> descriptorImageInfos{}; // keep alive until updateDescriptorSets is called
		descriptorImageInfos.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			const i32 numFrames = static_cast<i32>(vkCore.GetNumberOfFramesInFlight());
			const i32 viewIndex = ((static_cast<i32>(i) + frameOffset) % numFrames + numFrames) % numFrames;

			descriptorImageInfos.emplace_back(
				vulkanDynamicTextureBuffer->GetSampler(),
				vulkanDynamicTextureBuffer->GetImageViews()[viewIndex],
				descriptorType == DescriptorType::StorageImage ? vk::ImageLayout::eGeneral : vk::ImageLayout::eShaderReadOnlyOptimal
			);

			writeDescriptorSets.emplace_back(
				GetSpecificDescriptorSet(i),
				binding,
				0,
				1,
				ConvertToVulkanDescriptorType(descriptorType),
				&descriptorImageInfos.back()
			);
		}
		device.updateDescriptorSets(writeDescriptorSets, {});
	}

	void VulkanBaseShader::BindSampler2D(u32 binding, const std::shared_ptr<TextureArraySampler>& sampler)
	{
		if (!sampler)
		{
			//Log<LogLevel::Critical>("VulkanShader::BindSampler2D: Invalid TextureArraySampler pointer.");
			return;
		}

		const auto vulkanSampler = std::dynamic_pointer_cast<VulkanTextureArraySampler>(sampler);
		if (!vulkanSampler)
		{
			Log<LogLevel::Error>("VulkanShader::BindSampler2D: Invalid VulkanTextureArraySampler pointer.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();
		const auto descriptorImageInfos = vk::DescriptorImageInfo()
			.setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
			.setSampler(vulkanSampler->GetSampler());
		std::vector<vk::WriteDescriptorSet> writeDescriptorSets{};
		writeDescriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			writeDescriptorSets.emplace_back(
				GetSpecificDescriptorSet(i),
				binding,
				0,
				1,
				vk::DescriptorType::eSampler,
				&descriptorImageInfos
			);
		}
		device.updateDescriptorSets(writeDescriptorSets, {});
	}

	void VulkanBaseShader::BindTextureArray(u32 binding, const std::shared_ptr<TextureArray>& textureArray)
	{
		if (!textureArray)
		{
			Log<LogLevel::Critical>("VulkanShader::BindTextureArray: Invalid TextureArray pointer.");
			return;
		}

		const auto vulkanTextureArray = std::dynamic_pointer_cast<VulkanBaseTextureArray>(textureArray);
		if (!vulkanTextureArray)
		{
			Log<LogLevel::Error>("VulkanShader::BindTextureArray: Invalid VulkanBaseTextureArray pointer.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();
		const auto descriptorImageInfos = vk::DescriptorImageInfo()
			.setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
			.setImageView(vulkanTextureArray->getImageViews())
			.setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
		std::vector<vk::WriteDescriptorSet> writeDescriptorSets{};
		writeDescriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			writeDescriptorSets.emplace_back(
				GetSpecificDescriptorSet(i),
				binding,
				0,
				1,
				vk::DescriptorType::eSampledImage,
				&descriptorImageInfos
			);
		}
		device.updateDescriptorSets(writeDescriptorSets, {});
	}

	VulkanShaderData VulkanBaseShader::ProcessShaderData(const ShaderData& shaderData, std::map<const std::span<const u32>*, vk::ShaderModuleCreateInfo>& srcToShaderModulesMap)
	{
		Log<LogLevel::Trace>("VulkanShader::ProcessShaderData: Processing shader data of type {}.", shaderData.ShaderTypeToString());

		VulkanShaderData vulkanShaderData;

		vulkanShaderData.entryPoint = shaderData.entryPoint.empty() ? "main" : shaderData.entryPoint;
		if (shaderData.language == ShaderData::ShaderLanguage::SPIRV) // will always be true for now as the check is done earlier
		{
			if (!srcToShaderModulesMap.contains(&shaderData.bytecode))
				srcToShaderModulesMap.insert(
					std::make_pair(
						&shaderData.bytecode,
						vk::ShaderModuleCreateInfo(
							vk::ShaderModuleCreateFlags(),
							shaderData.bytecode.size_bytes(),
							shaderData.bytecode.data()
						)
					)
				);

			vulkanShaderData.moduleKey = &shaderData.bytecode;
		}
		// in the future, add support for other shader languages here (e.g., GLSL to SPIR-V compilation)
		vulkanShaderData.stage = ConvertToVulkanShaderStage(shaderData.type);
		vulkanShaderData.bindingDescriptions = std::vector(shaderData.descriptorType.begin(), shaderData.descriptorType.end());
		return vulkanShaderData;
	}

	vk::ShaderStageFlagBits VulkanBaseShader::ConvertToVulkanShaderStage(const ShaderType type)
	{
		vk::ShaderStageFlags stage;

		if (testBitMask(type, ShaderType::Vertex))
			stage |= vk::ShaderStageFlagBits::eVertex;
		if (testBitMask(type, ShaderType::Fragment))
			stage |= vk::ShaderStageFlagBits::eFragment;
		if (testBitMask(type, ShaderType::Compute))
			stage |= vk::ShaderStageFlagBits::eCompute;

		if (testBitMask(type, ShaderType::RayGen))
			stage |= vk::ShaderStageFlagBits::eRaygenKHR;
		if (testBitMask(type, ShaderType::RayAnyHit))
			stage |= vk::ShaderStageFlagBits::eAnyHitKHR;
		if (testBitMask(type, ShaderType::RayClosestHit))
			stage |= vk::ShaderStageFlagBits::eClosestHitKHR;
		if (testBitMask(type, ShaderType::RayMiss))
			stage |= vk::ShaderStageFlagBits::eMissKHR;
		if (testBitMask(type, ShaderType::RayIntersect))
			stage |= vk::ShaderStageFlagBits::eIntersectionKHR;

		if (stage == vk::ShaderStageFlags())
			Log<LogLevel::Error>("VulkanShader::ConvertToVulkanShaderStage: Unknown shader type provided: {}!", std::to_underlying(type));

		return static_cast<vk::ShaderStageFlagBits>(static_cast<u32>(stage)); // don't ask
	}

	vk::VertexInputRate VulkanBaseShader::ConvertToVulkanVertexInputRate(const VertexInputRate rate)
	{
		switch (rate)
		{
		case VertexInputRate::Vertex:
			return vk::VertexInputRate::eVertex;
		case VertexInputRate::Instance:
			return vk::VertexInputRate::eInstance;
		default:
			Log<LogLevel::Error>("VulkanShader::ConvertToVulkanVertexInputRate: Unknown vertex input rate provided: {}!", std::to_underlying(rate));
			return static_cast<vk::VertexInputRate>(0); // to silence compiler warning
		}
	}

	vk::DescriptorType VulkanBaseShader::ConvertToVulkanDescriptorType(const DescriptorType type)
	{
		switch (type)
		{
		case DescriptorType::UniformBuffer:
			return vk::DescriptorType::eUniformBuffer;
		case DescriptorType::Sampler:
			return vk::DescriptorType::eSampler;
		case DescriptorType::CombinedImageSampler:
			return vk::DescriptorType::eCombinedImageSampler;
		case DescriptorType::StorageBuffer:
			return vk::DescriptorType::eStorageBuffer;
		case DescriptorType::StorageImage:
			return vk::DescriptorType::eStorageImage;
		case DescriptorType::TLAS:
			return vk::DescriptorType::eAccelerationStructureKHR;
		case DescriptorType::SampledImage:
			return vk::DescriptorType::eSampledImage;
		default:
			Log<LogLevel::Error>("VulkanShader::ConvertToVulkanDescriptorType: Unknown descriptor type provided: {}!", std::to_underlying(type));
			return static_cast<vk::DescriptorType>(0); // to silence compiler warning
		}
	}



	vk::CompareOp VulkanShader::ConvertToVulkanCompareOp(const CompareOp compareOp)
	{
		switch (compareOp)
		{
		case CompareOp::Never:
			return vk::CompareOp::eNever;
		case CompareOp::Less:
			return vk::CompareOp::eLess;
		case CompareOp::Equal:
			return vk::CompareOp::eEqual;
		case CompareOp::LessOrEqual:
			return vk::CompareOp::eLessOrEqual;
		case CompareOp::Greater:
			return vk::CompareOp::eGreater;
		case CompareOp::NotEqual:
			return vk::CompareOp::eNotEqual;
		case CompareOp::GreaterOrEqual:
			return vk::CompareOp::eGreaterOrEqual;
		case CompareOp::Always:
			return vk::CompareOp::eAlways;
		default:
			Log<LogLevel::Error>("VulkanShader::ConvertToVulkanCompareOp: Unknown compare op provided: {}!", std::to_underlying(compareOp));
			return vk::CompareOp::eAlways;
		}
	}

	VulkanShader::VulkanShader(const std::span<const ShaderData>& shaderDatas, const std::span<const VertexBindings>& vertexBindings, const std::span<const VertexAttributes>& vertexAttributes, const PipelineAttachments& attachments)
	{
		Log<LogLevel::Trace>("VulkanShader::VulkanShader: Creating Vulkan shader with {} shader stages.", shaderDatas.size());

		if (shaderDatas.empty())
			Log<LogLevel::Error>("VulkanShader::VulkanShader: No shader data provided!");

		std::vector<VulkanShaderData> vulkanShaderDatas;
		vulkanShaderDatas.reserve(shaderDatas.size());

		std::map<const std::span<const u32>*, vk::ShaderModuleCreateInfo> srcToShaderModuleMap;

		for (const auto& shaderData : shaderDatas)
		{
			if (shaderData.language != ShaderData::ShaderLanguage::SPIRV)
				Log<LogLevel::Error>("VulkanShader::VulkanShader: Unsupported shader language for Vulkan shader: {}!", std::to_underlying(shaderData.language));

			if (shaderData.type >= ShaderType::RayGen)
				Log<LogLevel::Error>("VulkanShader::VulkanShader: Unsupported shader type for Vulkan graphics pipeline shader: {}! For this shader type please use ray tracing pipeline", shaderData.ShaderTypeToString());

			Log<LogLevel::Debug>("VulkanShader::VulkanShader: Processing {} shader.", shaderData.ShaderTypeToString());

			vulkanShaderDatas.push_back(ProcessShaderData(shaderData, srcToShaderModuleMap));
		}

		CreateVulkanPipeline(vulkanShaderDatas, srcToShaderModuleMap, vertexBindings, vertexAttributes, attachments);
	}

	void VulkanShader::CreateVulkanPipeline(const std::span<VulkanShaderData>& vulkanShaderDatas, const std::map<const std::span<const u32>*, vk::ShaderModuleCreateInfo>& srcToShaderModulesMap, const std::span<const VertexBindings>& vertexBindings, const std::span<const VertexAttributes>& vertexAttributes, const PipelineAttachments& attachments)
	{
		const auto& app = Application::GetConstInstance();

		// Create shader modules and pipeline

		Log<LogLevel::Trace>("VulkanShader::CreateVulkanPipeline: Creating Vulkan pipeline with {} shader stages.", vulkanShaderDatas.size());
		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();

		std::vector<vk::PipelineShaderStageCreateInfo> shaderStages;
		shaderStages.reserve(vulkanShaderDatas.size());

		for (const auto& shaderData : vulkanShaderDatas)
			shaderStages.emplace_back(
				static_cast<vk::PipelineShaderStageCreateFlags>(0),
				shaderData.stage,
				VK_NULL_HANDLE,
				shaderData.entryPoint.c_str(),
				VK_NULL_HANDLE,
				&srcToShaderModulesMap.at(shaderData.moduleKey)
			);

		constexpr std::array dynamicStates = {
			vk::DynamicState::eViewport,
			vk::DynamicState::eScissor
		};

		const auto dynamicStateCreateInfo = vk::PipelineDynamicStateCreateInfo()
			.setDynamicStates(dynamicStates);

		std::vector<vk::VertexInputBindingDescription> bindingDescriptions;
		bindingDescriptions.reserve(vertexBindings.size());
		for (const auto& [stride, binding, inputRate] : vertexBindings)
			bindingDescriptions.emplace_back(
				binding,
				stride,
				ConvertToVulkanVertexInputRate(inputRate)
			);

		std::vector<vk::VertexInputAttributeDescription> attributeDescriptions;
		attributeDescriptions.reserve(vertexAttributes.size());
		for (const auto& [format, location, binding, offset] : vertexAttributes)
			attributeDescriptions.emplace_back(
				location,
				binding,
				ConvertFormatToVulkanFormat(format),
				offset
			);

		const auto vertexInputInfo = vk::PipelineVertexInputStateCreateInfo()
			.setVertexBindingDescriptions(bindingDescriptions)
			.setVertexAttributeDescriptions(attributeDescriptions);

		constexpr auto inputAssembly = vk::PipelineInputAssemblyStateCreateInfo()
			.setTopology(vk::PrimitiveTopology::eTriangleList)
			.setPrimitiveRestartEnable(vk::False);

		const auto viewport = vk::Viewport()
			.setWidth(static_cast<f32>(app.GetPixelWidth()))
			.setHeight(static_cast<f32>(app.GetPixelHeight()))
			.setMinDepth(0.0f)
			.setMaxDepth(1.0f)
			.setX(0.0f)
			.setY(0.0f);
		
		const auto scissor = vk::Rect2D()
			.setOffset({ 0, 0 })
			.setExtent({
				app.GetPixelWidth(),
				app.GetPixelHeight()
			});

		const auto viewportState = vk::PipelineViewportStateCreateInfo()
			.setViewports(viewport)
			.setScissors(scissor);

		constexpr auto rasterizer = vk::PipelineRasterizationStateCreateInfo()
			.setPolygonMode(vk::PolygonMode::eFill)
			.setLineWidth(1.0f)
			.setCullMode(vk::CullModeFlagBits::eNone);

		constexpr auto multisampling = vk::PipelineMultisampleStateCreateInfo()
			.setSampleShadingEnable(vk::False)
			.setRasterizationSamples(vk::SampleCountFlagBits::e1);

		constexpr auto colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
			vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA;

		constexpr auto alphaBlendAttachment = vk::PipelineColorBlendAttachmentState()
			.setColorWriteMask(colorWriteMask)
			.setBlendEnable(vk::True)
			.setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha)
			.setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
			.setColorBlendOp(vk::BlendOp::eAdd)
			.setSrcAlphaBlendFactor(vk::BlendFactor::eOne)
			.setDstAlphaBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
			.setAlphaBlendOp(vk::BlendOp::eAdd);

		constexpr auto opaqueAttachment = vk::PipelineColorBlendAttachmentState()
			.setColorWriteMask(colorWriteMask)
			.setBlendEnable(vk::False);

		// one blend state and one format per colour attachment, in attachment order
		std::vector<vk::PipelineColorBlendAttachmentState> colorBlendAttachments;
		std::vector<vk::Format> colorAttachmentFormats;
		if (attachments.colourAttachments.empty())
		{
			colorBlendAttachments.emplace_back(alphaBlendAttachment);
			colorAttachmentFormats.emplace_back(VulkanCore::GetInstance().GetSwapchainImageFormat());
		}
		else
		{
			colorBlendAttachments.reserve(attachments.colourAttachments.size());
			colorAttachmentFormats.reserve(attachments.colourAttachments.size());
			for (const auto& [format, blendEnabled] : attachments.colourAttachments)
			{
				colorBlendAttachments.emplace_back(blendEnabled ? alphaBlendAttachment : opaqueAttachment);
				colorAttachmentFormats.emplace_back(ConvertFormatToVulkanFormat(format));
			}
		}

		const auto colorBlending = vk::PipelineColorBlendStateCreateInfo()
			.setLogicOpEnable(vk::False)
			.setAttachments(colorBlendAttachments);

		auto pipelineRenderingInfo = vk::PipelineRenderingCreateInfo()
			.setColorAttachmentFormats(colorAttachmentFormats);

		auto depthStencil = vk::PipelineDepthStencilStateCreateInfo()
			.setDepthTestEnable(vk::False)
			.setDepthWriteEnable(vk::False)
			.setDepthCompareOp(vk::CompareOp::eAlways)
			.setDepthBoundsTestEnable(vk::False)
			.setStencilTestEnable(vk::False);

		if (attachments.depthAttachment.has_value())
		{
			const auto& [format, compareOp, depthWrite] = attachments.depthAttachment.value();
			pipelineRenderingInfo.setDepthAttachmentFormat(ConvertFormatToVulkanFormat(format));
			depthStencil
				.setDepthTestEnable(vk::True)
				.setDepthWriteEnable(depthWrite ? vk::True : vk::False)
				.setDepthCompareOp(ConvertToVulkanCompareOp(compareOp));
		}

		std::vector<vk::DescriptorSetLayoutBinding> bindings;

		for (const auto& shaderData : vulkanShaderDatas)
			for (const auto& [descriptorCount, binding, descriptorType, stageFlags] : shaderData.bindingDescriptions)
				bindings.emplace_back(
					binding,
					ConvertToVulkanDescriptorType(descriptorType),
					descriptorCount,
					ConvertToVulkanShaderStage(stageFlags)
				);

		const auto layoutInfo = vk::DescriptorSetLayoutCreateInfo()
			.setBindings(bindings);

		auto descriptorSetLayout = device.createDescriptorSetLayout(layoutInfo);
		if (!descriptorSetLayout)
			Log<LogLevel::Critical>("Failed to create descriptor set layout for Vulkan shader. Error: {}", vk::to_string(descriptorSetLayout.error()));
		m_DescriptorSetLayout = std::move(descriptorSetLayout).value();

		constexpr auto pushConstantRange = vk::PushConstantRange()
			.setOffset(0)
			.setSize(128) // TODO: make this configurable
			.setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment);

		const auto pipelineLayoutInfo = vk::PipelineLayoutCreateInfo()
			.setSetLayouts(*GetDescriptorSetLayout())
			.setPushConstantRanges(pushConstantRange);

		auto pipelineLayout = device.createPipelineLayout(pipelineLayoutInfo);
		if (!pipelineLayout)
			Log<LogLevel::Critical>("Failed to create pipeline layout for Vulkan shader. Error: {}", vk::to_string(pipelineLayout.error()));
		m_PipelineLayout = std::move(pipelineLayout).value();

		const auto pipelineInfo = vk::GraphicsPipelineCreateInfo()
			.setPNext(&pipelineRenderingInfo)
			.setStages(shaderStages)
			.setPVertexInputState(&vertexInputInfo)
			.setPInputAssemblyState(&inputAssembly)
			.setPViewportState(&viewportState)
			.setPRasterizationState(&rasterizer)
			.setPMultisampleState(&multisampling)
			.setPColorBlendState(&colorBlending)
			.setPDepthStencilState(&depthStencil)
			.setPDynamicState(&dynamicStateCreateInfo)
			.setLayout(GetPipelineLayout())
			.setSubpass(0);

		auto pipeline = device.createGraphicsPipeline(nullptr, pipelineInfo);
		if (!pipeline)
			Log<LogLevel::Critical>("Failed to create graphics pipeline for Vulkan shader. Error: {}", vk::to_string(pipeline.error()));
		m_Pipeline = std::move(pipeline).value();

		// build Descriptor Pool
		// TODO: make this dynamic based on actual usage

		std::vector<vk::DescriptorPoolSize> poolSize;

		for (const auto& shaderData : vulkanShaderDatas)
		{
			for (const auto& bindingDescription : shaderData.bindingDescriptions)
			{
				vk::DescriptorType descriptorType = ConvertToVulkanDescriptorType(bindingDescription.descriptorType);

				auto it = std::ranges::find_if(poolSize, [descriptorType](const vk::DescriptorPoolSize& size)
					{
						return size.type == descriptorType;
					});

				if (it != poolSize.end())
				{
					it->descriptorCount += bindingDescription.descriptorCount * static_cast<u32>(vkCore.GetNumberOfFramesInFlight());
				}
				else
				{
					poolSize.emplace_back(
						descriptorType,
						bindingDescription.descriptorCount * static_cast<u32>(vkCore.GetNumberOfFramesInFlight())
					);
				}
			}
		}

		const auto poolInfo = vk::DescriptorPoolCreateInfo()
			.setFlags(vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet)
			.setPoolSizes(poolSize)
			.setMaxSets(static_cast<u32>(vkCore.GetNumberOfFramesInFlight()));

		auto descriptorPool = device.createDescriptorPool(poolInfo);
		if (!descriptorPool)
			Log<LogLevel::Critical>("Failed to create descriptor pool for Vulkan shader. Error: {}", vk::to_string(descriptorPool.error()));
		m_DescriptorPool = std::move(descriptorPool).value();
		const auto allocInfo = vk::DescriptorSetAllocateInfo()
			.setDescriptorPool(m_DescriptorPool)
			.setSetLayouts(*GetDescriptorSetLayout());

		std::vector<vk::raii::DescriptorSet> descriptorSets;
		descriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			auto descriptorSet = device.allocateDescriptorSets(allocInfo);
			if (!descriptorSet)
				Log<LogLevel::Critical>("Failed to allocate descriptor set for Vulkan shader. Error: {}", vk::to_string(descriptorSet.error()));
			descriptorSets.push_back(std::move(descriptorSet.value().front()));
		}

		m_DescriptorSets = std::move(descriptorSets);
	}

	VulkanRayTracingShader::VulkanRayTracingShader(const std::span<const ShaderData>& shaderDatas)
	{
		Log<LogLevel::Trace>("VulkanShader::VulkanShader: Creating Vulkan shader with {} shader stages.", shaderDatas.size());

		if (shaderDatas.empty())
			Log<LogLevel::Error>("VulkanShader::VulkanShader: No shader data provided!");

		std::vector<VulkanShaderData> vulkanShaderDatas;
		vulkanShaderDatas.reserve(shaderDatas.size());

		std::map<const std::span<const u32>*, vk::ShaderModuleCreateInfo> srcToShaderModuleMap;

		for (const auto& shaderData : shaderDatas)
		{
			if (shaderData.language != ShaderData::ShaderLanguage::SPIRV)
				Log<LogLevel::Error>("VulkanShader::VulkanShader: Unsupported shader language for Vulkan shader: {}!", std::to_underlying(shaderData.language));

			if (shaderData.type < ShaderType::RayGen)
				Log<LogLevel::Error>("VulkanRayTracingShader::VulkanRayTracingShader: Unsupported shader type for Vulkan ray tracing pipeline shader: {}! For this shader type please use graphics pipeline", shaderData.ShaderTypeToString());

			Log<LogLevel::Debug>("VulkanShader::VulkanShader: Processing {} shader.", shaderData.ShaderTypeToString());

			vulkanShaderDatas.push_back(ProcessShaderData(shaderData, srcToShaderModuleMap));
		}

		CreateVulkanRayTracingPipeline(vulkanShaderDatas, srcToShaderModuleMap);
		CreateShaderBindingTable(m_ShaderGroupCount);
	}

	void VulkanRayTracingShader::BindTLAS(u32 binding, const std::shared_ptr<BaseTLAS>& tlas)
	{
		const auto vulkanTLASBuffer = std::dynamic_pointer_cast<VulkanTLAS>(tlas);

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();

		const auto descriptorAccelerationStructureInfo = vk::WriteDescriptorSetAccelerationStructureKHR()
			.setPAccelerationStructures(&*vulkanTLASBuffer->GetTLAS())
			.setAccelerationStructureCount(1);

		std::vector<vk::WriteDescriptorSet> writeDescriptorSets{};
		writeDescriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			writeDescriptorSets.emplace_back(
				GetSpecificDescriptorSet(i),
				binding,
				0,
				1,
				vk::DescriptorType::eAccelerationStructureKHR,
				nullptr,
				nullptr,
				nullptr,
				&descriptorAccelerationStructureInfo
			);
		}

		device.updateDescriptorSets(writeDescriptorSets, {});
	}

	void VulkanRayTracingShader::CreateVulkanRayTracingPipeline(const std::span<VulkanShaderData>& vulkanShaderDatas, const std::map<const std::span<const u32>*, vk::ShaderModuleCreateInfo>& srcToShaderModulesMap)
	{
		//const auto& app = Application::GetConstInstance();

		Log<LogLevel::Trace>("VulkanShader::CreateVulkanRayTracingPipeline: Creating Vulkan ray tracing pipeline with {} shader stages.", vulkanShaderDatas.size());

		const auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();

		std::vector<vk::PipelineShaderStageCreateInfo> shaderStages;
		shaderStages.reserve(vulkanShaderDatas.size());
		std::vector<vk::RayTracingShaderGroupCreateInfoKHR> shaderGroups;
		shaderGroups.reserve(vulkanShaderDatas.size());

		std::vector<vk::DescriptorSetLayoutBinding> bindings;

		u32 raygenIdx = VK_SHADER_UNUSED_KHR;
		u32 missIdx   = VK_SHADER_UNUSED_KHR;
		u32 chitIdx   = VK_SHADER_UNUSED_KHR;
		u32 ahitIdx   = VK_SHADER_UNUSED_KHR;

		for (u32 i = 0; i < vulkanShaderDatas.size(); i++)
		{
			const auto& [entryPoint, moduleKey, stage, bindingDescriptions] = vulkanShaderDatas[i];

			shaderStages.emplace_back(
				static_cast<vk::PipelineShaderStageCreateFlags>(0),
				stage,
				VK_NULL_HANDLE,
				entryPoint.c_str(),
				VK_NULL_HANDLE,
				&srcToShaderModulesMap.at(moduleKey)
			);

			switch (stage)
			{
			case vk::ShaderStageFlagBits::eRaygenKHR:     raygenIdx = i; break;
			case vk::ShaderStageFlagBits::eMissKHR:       missIdx   = i; break;
			case vk::ShaderStageFlagBits::eClosestHitKHR: chitIdx   = i; break;
			case vk::ShaderStageFlagBits::eAnyHitKHR:     ahitIdx   = i; break;
			default:
				Log<LogLevel::Error>("...Unsupported shader stage: {}!", vk::to_string(stage));
			}

			for (const auto& [descriptorCount, binding, descriptorType, stageFlags] : bindingDescriptions)
				bindings.emplace_back(
					binding,
					ConvertToVulkanDescriptorType(descriptorType),
					descriptorCount,
					ConvertToVulkanShaderStage(stageFlags)
				);
		}

		shaderGroups.emplace_back(vk::RayTracingShaderGroupTypeKHR::eGeneral, raygenIdx);
		shaderGroups.emplace_back(vk::RayTracingShaderGroupTypeKHR::eGeneral, missIdx);
		shaderGroups.emplace_back(vk::RayTracingShaderGroupTypeKHR::eTrianglesHitGroup,VK_SHADER_UNUSED_KHR, chitIdx, ahitIdx);

		const auto layoutInfo = vk::DescriptorSetLayoutCreateInfo()
			.setBindings(bindings);

		auto descriptorSetLayout = device.createDescriptorSetLayout(layoutInfo);
		if (!descriptorSetLayout)
			Log<LogLevel::Critical>("Failed to create descriptor set layout for Vulkan ray tracing shader. Error: {}", vk::to_string(descriptorSetLayout.error()));
		m_DescriptorSetLayout = std::move(descriptorSetLayout).value();

		constexpr auto pushConstantRange = vk::PushConstantRange()
			.setOffset(0)
			.setSize(128) // TODO: make this configurable
			.setStageFlags(vk::ShaderStageFlagBits::eRaygenKHR | vk::ShaderStageFlagBits::eClosestHitKHR | vk::ShaderStageFlagBits::eMissKHR | vk::ShaderStageFlagBits::eAnyHitKHR);

		const auto pipelineLayoutInfo = vk::PipelineLayoutCreateInfo()
			.setSetLayouts(*m_DescriptorSetLayout)
			.setPushConstantRanges(pushConstantRange);

		auto pipelineLayout = device.createPipelineLayout(pipelineLayoutInfo);
		if (!pipelineLayout)
			Log<LogLevel::Critical>("Failed to create pipeline layout for Vulkan ray tracing shader. Error: {}", vk::to_string(pipelineLayout.error()));
		m_PipelineLayout = std::move(pipelineLayout).value();

		constexpr auto rayTracingPipelineInfoFlagsInfo = vk::PipelineCreateFlags2CreateInfo(vk::PipelineCreateFlagBits2::eRayTracingSkipAabbsKHR | vk::PipelineCreateFlagBits2::eLinkTimeOptimizationEXT);

		const auto rayTracingPipelineInfo = vk::RayTracingPipelineCreateInfoKHR()
			.setPNext(&rayTracingPipelineInfoFlagsInfo)
			.setStages(shaderStages)
			.setGroups(shaderGroups)
			.setMaxPipelineRayRecursionDepth(1)
			.setLayout(m_PipelineLayout);

		auto rayTracingPipeline = device.createRayTracingPipelineKHR(nullptr, nullptr, rayTracingPipelineInfo);
		if (!rayTracingPipeline)
			Log<LogLevel::Critical>("Failed to create ray tracing pipeline for Vulkan shader. Error: {}", vk::to_string(rayTracingPipeline.error()));
		m_Pipeline = std::move(rayTracingPipeline).value();

		m_ShaderGroupCount = static_cast<u32>(shaderGroups.size());

		std::vector<vk::DescriptorPoolSize> poolSize;

		for (const auto& shaderData : vulkanShaderDatas)
		{
			for (const auto& bindingDescription : shaderData.bindingDescriptions)
			{
				vk::DescriptorType descriptorType = ConvertToVulkanDescriptorType(bindingDescription.descriptorType);

				auto it = std::ranges::find_if(poolSize, [descriptorType](const vk::DescriptorPoolSize& size)
					{
						return size.type == descriptorType;
					});

				if (it != poolSize.end())
				{
					it->descriptorCount += bindingDescription.descriptorCount * static_cast<u32>(vkCore.GetNumberOfFramesInFlight());
				}
				else
				{
					poolSize.emplace_back(
						descriptorType,
						bindingDescription.descriptorCount * static_cast<u32>(vkCore.GetNumberOfFramesInFlight())
					);
				}
			}
		}

		const auto poolInfo = vk::DescriptorPoolCreateInfo()
			.setFlags(vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet)
			.setPoolSizes(poolSize)
			.setMaxSets(static_cast<u32>(vkCore.GetNumberOfFramesInFlight()));

		auto descriptorPool = device.createDescriptorPool(poolInfo);
		if (!descriptorPool)
			Log<LogLevel::Critical>("Failed to create descriptor pool for Vulkan ray tracing shader. Error: {}", vk::to_string(descriptorPool.error()));
		m_DescriptorPool = std::move(descriptorPool).value();
		const auto allocInfo = vk::DescriptorSetAllocateInfo()
			.setDescriptorPool(m_DescriptorPool)
			.setSetLayouts(*m_DescriptorSetLayout);

		std::vector<vk::raii::DescriptorSet> descriptorSets;
		descriptorSets.reserve(vkCore.GetNumberOfFramesInFlight());

		for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
		{
			auto descriptorSet = device.allocateDescriptorSets(allocInfo);
			if (!descriptorSet)
				Log<LogLevel::Critical>("Failed to allocate descriptor set for Vulkan ray tracing shader. Error: {}", vk::to_string(descriptorSet.error()));
			descriptorSets.emplace_back(std::move(descriptorSet.value().front()));
		}

		m_DescriptorSets = std::move(descriptorSets);
	}

	void VulkanRayTracingShader::CreateShaderBindingTable(const u32 numberOfGroups)
	{
		const auto& vkCore = VulkanCore::GetInstance();
		const auto& RTProps = vkCore.GetRayTracingPipelineProperties();

		if (numberOfGroups < 3)
		{
			Log<LogLevel::Error>("VulkanRayTracingShader::CreateShaderBindingTable: Expected at least 3 shader groups (raygen/miss/hit), got {}.", numberOfGroups);
			return;
		}
		if (numberOfGroups > 3)
			Log<LogLevel::Warn>("VulkanRayTracingShader::CreateShaderBindingTable: Extra shader groups will be ignored. Count: {}.", numberOfGroups);

		const u32 handleSize = RTProps.shaderGroupHandleSize;
		const u32 handleAlignment = RTProps.shaderGroupHandleAlignment;
		const u32 baseAlignment = RTProps.shaderGroupBaseAlignment;

		const uSize shaderHandleSize = handleSize * numberOfGroups;
		auto shaderHandleReturn = GetPipeline().getRayTracingShaderGroupHandlesKHR<u8>(0, numberOfGroups, shaderHandleSize);
		if (!shaderHandleReturn)
			Log<LogLevel::Critical>("Failed to get ray tracing shader group handles for Vulkan shader. Error: {}", vk::to_string(shaderHandleReturn.error()));
		m_ShaderHandles = std::move(shaderHandleReturn.value());

		const u32 handleSizeAligned = alignUp(handleSize, handleAlignment);
		const u32 recordStride = alignUp(handleSizeAligned, baseAlignment);
		const u32 raygenSize   = recordStride;
		const u32 missSize     = recordStride;
		const u32 hitSize      = recordStride;
		const u32 callableSize = recordStride; // Callable shaders not supported yet

		constexpr u32 raygenOffset   = 0;
		const u32 missOffset     = raygenOffset + raygenSize;
		const u32 hitOffset      = missOffset + missSize;
		const u32 callableOffset = hitOffset + hitSize;

		const vk::DeviceSize bufferSize = callableOffset + callableSize;

		const auto& allocator = vkCore.GetVulkanMemoryAllocator();

		const auto& queueIndices = vkCore.GetAllUniqueQueuesIndices();

		constexpr auto bufferUsageInfo2 = vk::BufferUsageFlags2CreateInfo()
			.setUsage(
				vk::BufferUsageFlagBits2::eShaderDeviceAddress |
				vk::BufferUsageFlagBits2::eShaderBindingTableKHR
			);

		const auto bufferInfo = vk::BufferCreateInfo()
			.setPNext(&bufferUsageInfo2)
			.setSize(bufferSize)
			.setSharingMode(vk::SharingMode::eConcurrent)
			.setQueueFamilyIndices(queueIndices);

		constexpr vma::AllocationCreateInfo allocInfo = vma::AllocationCreateInfo()
			.setUsage(vma::MemoryUsage::eAutoPreferDevice)
			.setFlags(vma::AllocationCreateFlagBits::eMapped | vma::AllocationCreateFlagBits::eHostAccessRandom);

		vma::AllocationInfo allocationInfo;
		auto SBTBufferReturn = allocator.createBuffer(bufferInfo, allocInfo, vk::Optional(allocationInfo));
		if (!SBTBufferReturn)
			Log<LogLevel::Critical>("Failed to create shader binding table buffer for Vulkan ray tracing shader. Error: {}", vk::to_string(SBTBufferReturn.error()));
		m_SBTBuffer = std::move(SBTBufferReturn).value();

		const auto pData = static_cast<u8*>(allocationInfo.pMappedData);

		std::memcpy(pData + raygenOffset, m_ShaderHandles.data() + 0 * handleSize, handleSize);
		std::memcpy(pData + missOffset, m_ShaderHandles.data() + 1 * handleSize, handleSize);
		std::memcpy(pData + hitOffset, m_ShaderHandles.data() + 2 * handleSize, handleSize);
		std::memcpy(pData + callableOffset, m_ShaderHandles.data() + 3 * handleSize, handleSize);

		const auto SBTBufferDeviceAddress = vkCore.GetDevice().getBufferAddress(vk::BufferDeviceAddressInfo().setBuffer(m_SBTBuffer));

		m_RayGenShaderSBTEntry
			.setDeviceAddress(SBTBufferDeviceAddress + raygenOffset)
			.setSize(raygenSize)
			.setStride(recordStride);

		m_HitGroupSBTEntry
			.setDeviceAddress(SBTBufferDeviceAddress + hitOffset)
			.setSize(hitSize)
			.setStride(recordStride);

		m_MissGroupSBTEntry
			.setDeviceAddress(SBTBufferDeviceAddress + missOffset)
			.setSize(missSize)
			.setStride(recordStride);

		m_CallableGroupSBTEntry
			.setDeviceAddress(SBTBufferDeviceAddress + callableOffset)
			.setSize(callableSize)
			.setStride(callableSize);
	}
}
