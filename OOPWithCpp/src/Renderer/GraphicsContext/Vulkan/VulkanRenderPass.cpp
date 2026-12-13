#include <expected>

#include "VulkanRenderPass.hpp"
#include "VulkanRendererCore.hpp"
#include "Application.hpp"

#include "VulkanCore.hpp"
#include "VulkanShader.hpp"
#include "VulkanBuffers.hpp"

#include <vulkan/vulkan_format_traits.hpp>

#include <imgui.h>

#include "glm/gtc/type_ptr.hpp"


namespace OWC::Graphics
{
	VulkanRenderPass::VulkanRenderPass(const RenderPassType type)
		: RenderPassData(type)
	{
		const VulkanCore& vkCore = VulkanCore::GetInstance();

		if (type == RenderPassType::Static)
		{
			m_CommandBuffers = vkCore.GetGraphicsCommandBuffer();
			for (auto& cmdBuf : m_CommandBuffers)
				if (const auto& result = cmdBuf.begin(vk::CommandBufferBeginInfo()); !result)
					Log<LogLevel::Critical>("Failed to begin command buffer: {}", vk::to_string(result.error()));
		}
		else if (type == RenderPassType::Dynamic)
			m_CommandBuffers = vkCore.GetDynamicGraphicsCommandBuffer();
		else if (type == RenderPassType::StaticRayTracing)
		{
			m_CommandBuffers = vkCore.GetComputeCommandBuffer();
			for (auto& cmdBuf : m_CommandBuffers)
				if (const auto& result = cmdBuf.begin(vk::CommandBufferBeginInfo()); !result)
					Log<LogLevel::Critical>("Failed to begin command buffer: {}", vk::to_string(result.error()));
		}
		else if (type == RenderPassType::DynamicRayTracing)
			m_CommandBuffers = vkCore.GetDynamicComputeCommandBuffer();
		else
			Log<LogLevel::Critical>("Invalid RenderPassType specified when creating VulkanRenderPass");

		m_QueueFamily = testBitMask(type, RenderPassType::RayTracingBit) ? vkCore.GetComputeQueueIndex() : vkCore.GetGraphicsQueueIndex();
	}

	void VulkanRenderPass::PushConstant(const BaseShader& shader, const uSize size, const void* dataPtr)
	{
		auto info = vk::PushConstantsInfo()
			.setLayout(dynamic_cast<const VulkanBaseShader&>(shader).GetPipelineLayout())
			.setOffset(0)
			.setSize(size)
			.setPValues(dataPtr);

		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
			info.setStageFlags(vk::ShaderStageFlagBits::eClosestHitKHR | vk::ShaderStageFlagBits::eRaygenKHR | vk::ShaderStageFlagBits::eMissKHR | vk::ShaderStageFlagBits::eAnyHitKHR);
		else
			info.setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment);

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
			m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()].pushConstants2(info);
		else
			for (const auto& cmdBuf : m_CommandBuffers)
				cmdBuf.pushConstants2(info);
	}

	void VulkanRenderPass::TransitionImage(const std::shared_ptr<TextureImage>& textureBuffer, const AccessMask dstAccessMask, const StageMask dstStageMask, const ImageLayout newLayout)
	{
		const auto image = std::dynamic_pointer_cast<VulkanStorageImage>(textureBuffer);
		if (!image) {
			Log<LogLevel::Error>("VulkanRenderPass::TransitionImage: texture is not a VulkanStorageImage");
			return;
		}

		const bool sameFamily = image->GetLastQueueFamily() == m_QueueFamily;

		const vk::PipelineStageFlags2 srcStage  = sameFamily ? image->GetCurrentPipelineStageFlags() : vk::PipelineStageFlagBits2::eNone;
		const vk::AccessFlags2        srcAccess = sameFamily ? image->GetCurrentAccessFlags()        : vk::AccessFlagBits2::eNone;

		const vk::Format format = image->GetFormat();
		vk::ImageAspectFlags aspect{};
		if (vk::hasDepthComponent(format))   aspect |= vk::ImageAspectFlagBits::eDepth;
		if (vk::hasStencilComponent(format)) aspect |= vk::ImageAspectFlagBits::eStencil;
		if (!aspect)                         aspect  = vk::ImageAspectFlagBits::eColor;

		const auto barrier = vk::ImageMemoryBarrier2()
			.setSrcStageMask(srcStage)
			.setSrcAccessMask(srcAccess)
			.setDstStageMask(GetVulkanPipelineStageMask(dstStageMask))
			.setDstAccessMask(GetVulkanAccessMask(dstAccessMask))
			.setOldLayout(image->GetCurrentLayout())
			.setNewLayout(GetVulkanImageLayout(newLayout))
			.setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
			.setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
			.setImage(image->GetImage())
			.setSubresourceRange(vk::ImageSubresourceRange()
				.setAspectMask(aspect)
				.setBaseMipLevel(0)
				.setLevelCount(1)
				.setBaseArrayLayer(0)
				.setLayerCount(1));

		image->SetCurrentAccessFlags(GetVulkanAccessMask(dstAccessMask));
		image->SetCurrentImageLayout(GetVulkanImageLayout(newLayout));
		image->SetCurrentPipelineStageFlags(GetVulkanPipelineStageMask(dstStageMask));
		image->SetLastQueueFamily(m_QueueFamily);

		const auto dependencyInfo = vk::DependencyInfo().setImageMemoryBarriers(barrier);

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
			m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()].pipelineBarrier2(dependencyInfo);
		else
			for (const auto& cmdBuf : m_CommandBuffers)
				cmdBuf.pipelineBarrier2(dependencyInfo);
	}

	void VulkanRenderPass::TransitionImage(const std::shared_ptr<DynamicTextureBuffer>& textureBuffer, const AccessMask dstAccessMask, const  StageMask dstStageMask, const ImageLayout newLayout)
	{
		const auto vulkanTextureBuffer = std::dynamic_pointer_cast<VulkanDynamicTextureBuffer>(textureBuffer);

		auto barrier = vk::ImageMemoryBarrier2()
			.setSrcAccessMask(vulkanTextureBuffer->GetCurrentAccessFlags())
			.setDstAccessMask(GetVulkanAccessMask(dstAccessMask))
			.setOldLayout(vulkanTextureBuffer->GetCurrentLayout())
			.setNewLayout(GetVulkanImageLayout(newLayout))
			.setSrcStageMask(vulkanTextureBuffer->GetCurrentPipelineStageFlags())
			.setDstStageMask(GetVulkanPipelineStageMask(dstStageMask))
			.setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
			.setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
			.setSubresourceRange(vk::ImageSubresourceRange()
				.setAspectMask(vk::ImageAspectFlagBits::eColor)
				.setBaseMipLevel(0)
				.setLevelCount(1)
				.setBaseArrayLayer(0)
				.setLayerCount(1)
			);

		vulkanTextureBuffer->SetCurrentAccessFlags(GetVulkanAccessMask(dstAccessMask));
		vulkanTextureBuffer->SetCurrentImageLayout(GetVulkanImageLayout(newLayout));
		vulkanTextureBuffer->SetCurrentPipelineStageFlags(GetVulkanPipelineStageMask(dstStageMask));

		const auto dependencyInfo = vk::DependencyInfo().setImageMemoryBarriers(barrier);

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			barrier.setImage(vulkanTextureBuffer->GetImage());

			m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()].pipelineBarrier2(dependencyInfo);
		}
		else
			for (uSize i = 0; i < VulkanCore::GetInstance().GetNumberOfFramesInFlight(); i++)
			{
				const auto& cmdBuf = m_CommandBuffers[i];

				barrier.setImage(*vulkanTextureBuffer->GetImages()[i]);

				cmdBuf.pipelineBarrier2(dependencyInfo);
			}
	}

	void VulkanRenderPass::CopyImage(const std::shared_ptr<TextureImage>& srcImage, const std::shared_ptr<DynamicTextureBuffer>& dstImage)
	{
		// vk::CopyImageInfo2
		const auto vkSrcImage = std::dynamic_pointer_cast<VulkanStorageImage>(srcImage);
		const auto vkDstImage = std::dynamic_pointer_cast<VulkanDynamicTextureBuffer>(dstImage);

		if (vkSrcImage->GetWidth() != vkDstImage->GetWidth() || vkSrcImage->GetHeight() != vkDstImage->GetHeight())
		{
			Log<LogLevel::Error>("Attempted to copy image from source to destination with different dimensions. This is not allowed.");
			return;
		}

		const auto imageCopy = vk::ImageCopy2()
			.setSrcSubresource(vk::ImageSubresourceLayers()
				.setAspectMask(vk::ImageAspectFlagBits::eColor)
				.setMipLevel(0)
				.setBaseArrayLayer(0)
				.setLayerCount(1))
			.setSrcOffset(vk::Offset3D(0, 0, 0))
			.setDstSubresource(vk::ImageSubresourceLayers()
				.setAspectMask(vk::ImageAspectFlagBits::eColor)
				.setMipLevel(0)
				.setBaseArrayLayer(0)
				.setLayerCount(1))
			.setDstOffset(vk::Offset3D(0, 0, 0))
			.setExtent(vk::Extent3D(
				vkSrcImage->GetWidth(),
				vkSrcImage->GetHeight(),
				1));

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			const auto copyInfo = vk::CopyImageInfo2()
				.setSrcImage(vkSrcImage->GetImage())
				.setDstImage(vkDstImage->GetImage())
				.setSrcImageLayout(vkSrcImage->GetCurrentLayout())
				.setDstImageLayout(vkDstImage->GetCurrentLayout())
				.setRegions(imageCopy);

			m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()].copyImage2(copyInfo);
		}
		else
			for (uSize i = 0; i < m_CommandBuffers.size(); i++)
			{
				const auto copyInfo = vk::CopyImageInfo2()
					.setSrcImage(vkSrcImage->GetImage())
					.setDstImage(vkDstImage->GetImages()[i])
					.setSrcImageLayout(vkSrcImage->GetCurrentLayout())
					.setDstImageLayout(vkDstImage->GetCurrentLayout())
					.setRegions(imageCopy);

				const auto& cmdBuf = m_CommandBuffers[i];
				cmdBuf.copyImage2(copyInfo);
			}
	}

	void VulkanRenderPass::BeginDynamicPass()
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::Static))
		{
			Log<LogLevel::Error>("Attempted to begin dynamic pass on a static render pass. This is not allowed.");
			return;
		}

		const auto& cmdBuf = m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()];
		if (const auto& result = cmdBuf.begin(vk::CommandBufferBeginInfo().setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit)); !result)
			Log<LogLevel::Critical>("Failed to begin command buffer: {}", vk::to_string(result.error()));
	}

	void VulkanRenderPass::BeginRasterPass()
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("Attempted to begin raster pass on a ray tracing render pass. This is not allowed.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			const uSize frameIndex = vkCore.GetCurrentFrameIndex();
			const vk::CommandBuffer& cmdBuf = m_CommandBuffers[frameIndex];

			const std::array renderingAttachmentInfo = {
				vk::RenderingAttachmentInfo()
					.setImageView(vkCore.GetSwapchainImageViews()[frameIndex])
					.setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
					.setLoadOp(vk::AttachmentLoadOp::eLoad)
					.setStoreOp(vk::AttachmentStoreOp::eStore)
			};

			const vk::Rect2D rect(
				vk::Offset2D(0, 0),
				{
					Application::GetInstance().GetPixelWidth(),
					Application::GetInstance().GetPixelHeight()
				});

			cmdBuf.beginRendering(vk::RenderingInfo()
				.setRenderArea(rect)
				.setLayerCount(1)
				.setColorAttachmentCount(1)
				.setColorAttachments(renderingAttachmentInfo)
			);

			cmdBuf.setViewport(0, vk::Viewport(0.0f, 0.0f,
				static_cast<f32>(Application::GetInstance().GetPixelWidth()),
				static_cast<f32>(Application::GetInstance().GetPixelHeight()),
				0.0f, 1.0f));
			cmdBuf.setScissor(0, rect);
		}
		else
		{
			const uSize numOfFrames = vkCore.GetNumberOfFramesInFlight();

			for (uSize i = 0; i < numOfFrames; i++)
			{
				auto& cmdBuf = m_CommandBuffers[i];

				const std::array renderingAttachmentInfo = {
					vk::RenderingAttachmentInfo()
						.setImageView(vkCore.GetSwapchainImageViews()[i])
						.setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
						.setLoadOp(vk::AttachmentLoadOp::eLoad)
						.setStoreOp(vk::AttachmentStoreOp::eStore)
				};

				const vk::Rect2D rect(
					vk::Offset2D(0, 0),
					{
						Application::GetInstance().GetPixelWidth(),
						Application::GetInstance().GetPixelHeight()
					});

				cmdBuf.beginRendering(vk::RenderingInfo()
					.setRenderArea(rect)
					.setLayerCount(1)
					.setColorAttachmentCount(1)
					.setColorAttachments(renderingAttachmentInfo)
				);

				cmdBuf.setViewport(0, vk::Viewport(0.0f, 0.0f,
					static_cast<f32>(Application::GetInstance().GetPixelWidth()),
					static_cast<f32>(Application::GetInstance().GetPixelHeight()),
					0.0f, 1.0f));
				cmdBuf.setScissor(0, rect);
			}
		}
	}

	void VulkanRenderPass::BeginRasterPass(const std::span<const RenderAttachment> renderAttachments, const std::shared_ptr<TextureImage>& depthImage, const Vec2u32 resolution)
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("Attempted to begin raster pass on a ray tracing render pass. This is not allowed.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();

		std::vector<vk::RenderingAttachmentInfo> renderingAttachmentInfos;
		renderingAttachmentInfos.reserve(renderAttachments.size());

		for (const auto& [imageAttachment, imageLayout, load, store, clearColour] : renderAttachments)
		{
			const auto vkImage = std::dynamic_pointer_cast<VulkanStorageImage>(imageAttachment);
			vk::ClearColorValue clearColorValue { 0.0f, 0.0f, 0.0f, 1.0f};

			if (clearColour.has_value())
			{
				const auto& colour = clearColour.value();
				static constexpr auto cpySize = std::min(sizeof(Colour), sizeof(vk::ClearColorValue::float32));
				std::memcpy(clearColorValue.float32.data(), glm::value_ptr(colour), cpySize);
			}

			renderingAttachmentInfos.emplace_back(vk::RenderingAttachmentInfo{}
				.setImageView(vkImage->GetImageView())
				.setImageLayout(GetVulkanImageLayout(imageLayout))
				.setLoadOp(GetVulkanAttachmentLoadOp(load))
				.setStoreOp(GetVulkanAttachmentStoreOp(store))
				.setClearValue(clearColorValue)
			);
		}

		const auto vulkanDepthImage = std::dynamic_pointer_cast<VulkanStorageImage>(depthImage);

		const auto depthInfo = vk::RenderingAttachmentInfo{}
			.setImageView(vulkanDepthImage->GetImageView())
			.setImageLayout(vulkanDepthImage->GetCurrentLayout())
			.setLoadOp(vk::AttachmentLoadOp::eClear)
			.setStoreOp(vk::AttachmentStoreOp::eDontCare)
			.setClearValue(vk::ClearDepthStencilValue(0.0f, 0)); // reverse-Z: 0 is the far

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			const uSize frameIndex = vkCore.GetCurrentFrameIndex();
			const vk::CommandBuffer& cmdBuf = m_CommandBuffers[frameIndex];

			const vk::Rect2D rect(
				vk::Offset2D(0, 0),
				{
					resolution.x,
					resolution.y
				});

			cmdBuf.beginRendering(vk::RenderingInfo()
				.setRenderArea(rect)
				.setLayerCount(1)
				.setColorAttachmentCount(1)
				.setColorAttachments(renderingAttachmentInfos)
				.setPDepthAttachment(&depthInfo)
			);

			cmdBuf.setViewport(0, vk::Viewport(0.0f, 0.0f,
				static_cast<f32>(resolution.x),
				static_cast<f32>(resolution.y),
				0.0f, 1.0f));
			cmdBuf.setScissor(0, rect);
		}
		else
		{
			const uSize numOfFrames = vkCore.GetNumberOfFramesInFlight();

			for (uSize i = 0; i < numOfFrames; i++)
			{
				auto& cmdBuf = m_CommandBuffers[i];

				const vk::Rect2D rect(
					vk::Offset2D(0, 0),
					{
					resolution.x,
					resolution.y
					});

				cmdBuf.beginRendering(vk::RenderingInfo()
					.setRenderArea(rect)
					.setLayerCount(1)
					.setColorAttachments(renderingAttachmentInfos)
					.setPDepthAttachment(&depthInfo)
				);

				cmdBuf.setViewport(0, vk::Viewport(0.0f, 0.0f,
					static_cast<f32>(resolution.x),
					static_cast<f32>(resolution.y),
					0.0f, 1.0f));
				cmdBuf.setScissor(0, rect);
			}
		}
	}

	void VulkanRenderPass::AddPipeline(const BaseShader& shader)
	{
		const auto& vulkanShader = dynamic_cast<const VulkanBaseShader&>(shader);
		const auto bindPoint = testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit) ? vk::PipelineBindPoint::eRayTracingKHR : vk::PipelineBindPoint::eGraphics;
		const auto& vkCore = VulkanCore::GetInstance();

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			const auto& cmdBuf = m_CommandBuffers[vkCore.GetCurrentFrameIndex()];
			cmdBuf.bindPipeline(bindPoint, vulkanShader.GetPipeline());

			cmdBuf.bindDescriptorSets(
				bindPoint,
				vulkanShader.GetPipelineLayout(),
				0,
				*vulkanShader.GetDescriptorSet(),
				{}
			);
		}
		else
			for (uSize i = 0; i < vkCore.GetNumberOfFramesInFlight(); i++)
			{
				auto& cmdBuf = m_CommandBuffers[i];
				cmdBuf.bindPipeline(bindPoint, vulkanShader.GetPipeline());

				cmdBuf.bindDescriptorSets(
					bindPoint,
					vulkanShader.GetPipelineLayout(),
					0,
					*vulkanShader.GetSpecificDescriptorSet(i),
					{}
				);
			}
	}

	void VulkanRenderPass::IndexBufferBind(const std::shared_ptr<GeneralBuffer>& buffer, const uSize offset)
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("IndexBufferBind called on a ray tracing render pass. This is not allowed.");
			return;
		}

		const auto vkBuffer = std::dynamic_pointer_cast<VulkanGeneralBuffer>(buffer);
		if (GetRenderPassType() == RenderPassType::Dynamic)
		{
			const uSize frameIndex = VulkanCore::GetInstance().GetCurrentFrameIndex();
			m_CommandBuffers[frameIndex].bindIndexBuffer(vkBuffer->GetBuffer(), offset, vk::IndexType::eUint32);
		}
		else
			for (auto& cmdBuf : m_CommandBuffers)
				cmdBuf.bindIndexBuffer(vkBuffer->GetBuffer(), offset, vk::IndexType::eUint32);
	}

	void VulkanRenderPass::Draw(const u32 vertexCount, const u32 instanceCount, const u32 firstVertex, const u32 firstInstance)
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("Draw called on a ray tracing render pass. This is not allowed.");
			return;
		}

		if (GetRenderPassType() == RenderPassType::Dynamic)
		{
			const uSize frameIndex = VulkanCore::GetInstance().GetCurrentFrameIndex();
			m_CommandBuffers[frameIndex].draw(vertexCount, instanceCount, firstVertex, firstInstance);
		}
		else
			for (auto& cmdBuf : m_CommandBuffers)
				cmdBuf.draw(vertexCount, instanceCount, firstVertex, firstInstance);
	}

	void VulkanRenderPass::DrawIndexedIndirect(const std::shared_ptr<GeneralBuffer>& indirectBuffer, const u32 indirectBufferOffset, const u32 indirectBufferCount)
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("Draw called on a ray tracing render pass. This is not allowed.");
			return;
		}

		const auto vkIndirectBuffer = std::dynamic_pointer_cast<VulkanGeneralBuffer>(indirectBuffer);
		const auto indirectBufferOffsetInBytes = indirectBufferOffset * static_cast<u32>(sizeof(vk::DrawIndexedIndirectCommand));

		if (GetRenderPassType() == RenderPassType::Dynamic)
		{
			const uSize frameIndex = VulkanCore::GetInstance().GetCurrentFrameIndex();
			m_CommandBuffers[frameIndex].drawIndexedIndirect(vkIndirectBuffer->GetBuffer(), indirectBufferOffsetInBytes, indirectBufferCount, sizeof(vk::DrawIndexedIndirectCommand));
		}
		else
			for (auto& cmdBuf : m_CommandBuffers)
				cmdBuf.drawIndexedIndirect(vkIndirectBuffer->GetBuffer(), indirectBufferOffsetInBytes, indirectBufferCount, sizeof(vk::DrawIndexedIndirectCommand));
	}

	void VulkanRenderPass::RayTrace(const BaseShader& shader, const u32 width, const u32 height, const u32 depth)
	{
		if (!testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("RayTrace called on a non ray tracing render pass. This is not allowed.");
			return;
		}

		const auto& vulkanShader = dynamic_cast<const VulkanRayTracingShader&>(shader);

		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
			m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()].traceRaysKHR(
				vulkanShader.GetRayGenShaderSBTEntry(),
				vulkanShader.GetMissGroupSBTEntry(),
				vulkanShader.GetHitGroupSBTEntry(),
				vulkanShader.GetCallableGroupSBTEntry(),
				width,
				height,
				depth
			);
		else
			for (auto& cmdBuf : m_CommandBuffers)
				cmdBuf.traceRaysKHR(
					vulkanShader.GetRayGenShaderSBTEntry(),
					vulkanShader.GetMissGroupSBTEntry(),
					vulkanShader.GetHitGroupSBTEntry(),
					vulkanShader.GetCallableGroupSBTEntry(),
					width,
					height,
					depth
				);
	}

	void VulkanRenderPass::EndRenderPass()
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
		{
			Log<LogLevel::Error>("EndRenderPass called on a ray tracing render pass. This is not allowed.");
			return;
		}

		const auto& vkCore = VulkanCore::GetInstance();

		if (testBitMask(GetRenderPassType(), RenderPassType::Static))
			for (uSize i = 0; i != vkCore.GetNumberOfFramesInFlight(); i++)
			{
				vk::raii::CommandBuffer& cmdBuf = m_CommandBuffers[i];
				cmdBuf.endRendering();
			}
		else
		{
			const vk::CommandBuffer& cmdBuf = m_CommandBuffers[vkCore.GetCurrentFrameIndex()];
			cmdBuf.endRendering();
		}
	}

	void VulkanRenderPass::EndPass()
	{
		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			if (const auto& result = m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()].end(); !result)
				Log<LogLevel::Critical>("Failed to end command buffer: {}", vk::to_string(result.error()));
		}
		else
			for (auto& cmdBuf : m_CommandBuffers)
				if (const auto& result = cmdBuf.end(); !result)
					Log<LogLevel::Critical>("Failed to end command buffer: {}", vk::to_string(result.error()));
	}

	void VulkanRenderPass::submitRenderPass(const std::span<const std::string_view> waitSemaphoreNames, const std::span<const std::string_view> startSemaphore, const std::span<const std::string_view> waitPreviousFrameSemaphoreNames)
	{
		const auto& vkCore = VulkanCore::GetInstance();

		const std::vector<vk::Semaphore> waitSemaphores = VulkanCore::GetSemaphoresFromNames(waitSemaphoreNames);
		const std::vector<vk::Semaphore> signalSemaphores = VulkanCore::GetSemaphoresFromNames(startSemaphore);
		const std::vector<vk::Semaphore> waitPreviousFrameSemaphores = VulkanCore::GetPreviousFrameSemaphoresFromNames(waitPreviousFrameSemaphoreNames, false);

		constexpr vk::PipelineStageFlags2 waitDestinationStageMask(vk::PipelineStageFlagBits2::eAllCommands);

		const auto cmdBufSubmitInfo = vk::CommandBufferSubmitInfo()
			.setCommandBuffer(*m_CommandBuffers[vkCore.GetCurrentFrameIndex()]);

		auto submitInfo = vk::SubmitInfo2()
			.setCommandBufferInfos(cmdBufSubmitInfo);

		std::vector<vk::SemaphoreSubmitInfo> waitSemaphoreSubmitInfos;
		waitSemaphoreSubmitInfos.reserve(waitSemaphores.size() + waitPreviousFrameSemaphores.size());
		if (!waitSemaphores.empty() || !waitPreviousFrameSemaphores.empty())
		{
			for (const auto& semaphore : waitSemaphores)
			{
				waitSemaphoreSubmitInfos.emplace_back(
					vk::SemaphoreSubmitInfo()
						.setSemaphore(semaphore)
						.setStageMask(waitDestinationStageMask)
						.setValue(0)
						.setDeviceIndex(0)
				);
			}
			for (const auto& semaphore : waitPreviousFrameSemaphores)
			{
				waitSemaphoreSubmitInfos.emplace_back(
					vk::SemaphoreSubmitInfo()
						.setSemaphore(semaphore)
						.setStageMask(waitDestinationStageMask)
						.setValue(0)
						.setDeviceIndex(0)
				);
			}

			submitInfo.setWaitSemaphoreInfos(waitSemaphoreSubmitInfos);
		}

		std::vector<vk::SemaphoreSubmitInfo> signalSemaphoreSubmitInfo;
		signalSemaphoreSubmitInfo.reserve(signalSemaphores.size());
		if (!signalSemaphores.empty())
		{
			for (const auto& semaphore : signalSemaphores)
			{
				signalSemaphoreSubmitInfo.emplace_back(
					vk::SemaphoreSubmitInfo()
						.setSemaphore(semaphore)
						.setStageMask(waitDestinationStageMask)
						.setValue(0)
						.setDeviceIndex(0)
				);
			}

			submitInfo.setSignalSemaphoreInfos(signalSemaphoreSubmitInfo);
		}

		vk::ResultValueType<void>::type result;
		if (testBitMask(GetRenderPassType(), RenderPassType::RayTracingBit))
			result = vkCore.GetComputeQueue().submit2(submitInfo);
		else
			result = vkCore.GetGraphicsQueue().submit2(submitInfo);

		if (!result)
			Log<LogLevel::Critical>("Failed to submit command buffer: {}", vk::to_string(result.error()));
	}

	void VulkanRenderPass::RestartRenderPass()
	{
		const VulkanCore& vkCore = VulkanCore::GetInstance();
		if (testBitMask(GetRenderPassType(), RenderPassType::Dynamic))
		{
			if (const auto& result = m_CommandBuffers[vkCore.GetCurrentFrameIndex()].reset(vk::CommandBufferResetFlags()); !result)
				Log<LogLevel::Critical>("Failed to reset command buffer: {}", vk::to_string(result.error()));
		}
		else
			Log<LogLevel::Critical>("RestartRenderPass can not be call on static render pass. This is not allowed.");
	}

	void VulkanRenderPass::DrawImGui(const std::span<const std::shared_ptr<VertexBuffer>> vertexBuffer, const std::span<const std::shared_ptr<IndexBuffer>> indexBuffer, ImDrawData* drawData)
	{
		if (drawData->DisplaySize.x <= 0.0f || drawData->DisplaySize.y <= 0.0f)
			return; // window minimized

		if (drawData->TotalVtxCount == 0 || drawData->TotalIdxCount == 0)
			return; // nothing to draw

		const auto& vkCore = VulkanCore::GetInstance();

		const vk::CommandBuffer& cmd = m_CommandBuffers[VulkanCore::GetInstance().GetCurrentFrameIndex()];
		const auto vulkanVertexBuffer = std::dynamic_pointer_cast<VulkanVertexBuffer>(vertexBuffer[vkCore.GetCurrentFrameIndex()]);
		const auto vulkanIndexBuffer = std::dynamic_pointer_cast<VulkanIndexBuffer>(indexBuffer[vkCore.GetCurrentFrameIndex()]);

    	if (drawData->TotalVtxCount > 0)
		{
    		[[assume(drawData->TotalVtxCount > 0)]];
			[[assume(drawData->TotalIdxCount > 0)]];

    		if (vulkanVertexBuffer->GetNumOfVertices() < static_cast<uSize>(drawData->TotalVtxCount))
			{
    			vulkanVertexBuffer->Resize(drawData->TotalVtxCount);
			}
    		if (vulkanIndexBuffer->GetNumberOfIndices() < static_cast<uSize>(drawData->TotalIdxCount))
			{
    			vulkanIndexBuffer->Resize(drawData->TotalIdxCount);
			}

    		uSize vtxOffset = 0;
    		uSize idxOffset = 0;
		    for (int n = 0; n < drawData->CmdListsCount; n++)
		    {
		        const ImDrawList* cmdList = drawData->CmdLists[n];
		    	const std::span<const ImDrawVert> vtxData(cmdList->VtxBuffer.Data, cmdList->VtxBuffer.Size);
		    	const std::span<const ImDrawIdx> idxData(cmdList->IdxBuffer.Data, cmdList->IdxBuffer.Size);
		    	vulkanVertexBuffer->Update(std::as_bytes(vtxData), vtxOffset);
		    	vulkanIndexBuffer->Update(std::as_bytes(idxData), idxOffset);
		        vtxOffset += cmdList->VtxBuffer.Size * sizeof(ImDrawVert);
		        idxOffset += cmdList->IdxBuffer.Size * sizeof(ImDrawIdx);
		    }
		}

    	cmd.bindVertexBuffers(0, vulkanVertexBuffer->GetBuffer(), { 0 });
    	cmd.bindIndexBuffer(vulkanIndexBuffer->GetBuffer(), 0, vk::IndexType::eUint32);

    	vk::Viewport viewport;
    	viewport.x = 0.0f;
    	viewport.y = 0.0f;
    	viewport.width = drawData->DisplaySize.x * drawData->FramebufferScale.x;
    	viewport.height = drawData->DisplaySize.y * drawData->FramebufferScale.y;
    	viewport.minDepth = 0.0f;
    	viewport.maxDepth = 1.0f;
    	cmd.setViewport(0, viewport);

    	const ImVec2 clipOff = drawData->DisplayPos;
    	const ImVec2 clipScale = drawData->FramebufferScale;

    	int globalVtxOffset = 0;
    	int globalIdxOffset = 0;

    	for (int n = 0; n < drawData->CmdListsCount; n++)
    	{
    	    const ImDrawList* cmdList = drawData->CmdLists[n];

    	    for (int i = 0; i < cmdList->CmdBuffer.Size; i++)
    	    {
    	        const ImDrawCmd& drawCmd = cmdList->CmdBuffer[i];

    	        /*if (drawCmd.UserCallback != nullptr)
    	        {
    	            // Support AddCallback (e.g. ImDrawCallback_ResetRenderState, or your own)
    	            if (drawCmd.UserCallback == ImDrawCallback_ResetRenderState)
    	            {
    	                // re-bind your default pipeline/state here
    	                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, m_ImGuiPipeline);
    	            }
    	            else
    	            {
    	                drawCmd.UserCallback(cmdList, &drawCmd);
    	            }
    	            continue;
    	        }*/

    	        // Clip rect -> scissor
    	        const ImVec2 clipMin((drawCmd.ClipRect.x - clipOff.x) * clipScale.x,
    	                        (drawCmd.ClipRect.y - clipOff.y) * clipScale.y);
    	        const ImVec2 clipMax((drawCmd.ClipRect.z - clipOff.x) * clipScale.x,
    	                        (drawCmd.ClipRect.w - clipOff.y) * clipScale.y);

    	        if (clipMax.x <= clipMin.x || clipMax.y <= clipMin.y)
    	            continue; // zero-area scissor, skip draw

    	        vk::Rect2D scissor{};
    	        scissor.offset.x = static_cast<int32_t>(clipMin.x);
    	        scissor.offset.y = static_cast<int32_t>(clipMin.y);
    	        scissor.extent.width  = static_cast<uint32_t>(clipMax.x - clipMin.x);
    	        scissor.extent.height = static_cast<uint32_t>(clipMax.y - clipMin.y);
    	        cmd.setScissor(0, scissor);

    	    	cmd.drawIndexed(
    	            drawCmd.ElemCount, 1,
    	            drawCmd.IdxOffset + globalIdxOffset,
    	            static_cast<i32>(drawCmd.VtxOffset) + globalVtxOffset,
    	            0);
    	    }

    	    globalIdxOffset += cmdList->IdxBuffer.Size;
    	    globalVtxOffset += cmdList->VtxBuffer.Size;
    	}
	}

	void VulkanRenderPass::AddToEndOfFrameCleanUp(std::move_only_function<void()>&& func)
	{
		VulkanCore::AddVulkanEndOfFrameCleanUpFunction(std::move(func));
	}

	uSize VulkanRenderPass::GetNumberOfFramesInFlight() const
	{
		return VulkanCore::GetInstance().GetNumberOfFramesInFlight();
	}

	void VulkanRenderPass::WaitTillIdle()
	{
		if (const auto& result = VulkanCore::GetInstance().GetDevice().waitIdle(); !result)
			Log<LogLevel::Critical>("Failed to wait for device idle: {}", vk::to_string(result.error()));
	}
}
