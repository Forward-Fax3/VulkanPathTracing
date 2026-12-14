#include <limits>
#include <ranges>
#include <mutex>
#include <map>
#include <expected>

#include "Core.hpp"

#include <vulkan/vulkan_raii.hpp>
#include <vulkan/vulkan_to_string.hpp>
#include <SDL3/SDL_vulkan.h>
#include <backends/imgui_impl_vulkan.h>

#include "Application.hpp"
#include "VulkanContext.hpp"

#include "VulkanCore.hpp"
#include "VulkanRenderPass.hpp"
#include "Log.hpp"


VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

#ifndef DIST
static void PrintVulkanDebugMessages(const vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity, const std::vector<std::string>& s_MessagesLogged)
{
	using enum vk::DebugUtilsMessageSeverityFlagBitsEXT;
	using enum OWC::LogLevel;

	std::string loggedMessage;
	for (const auto& msg : s_MessagesLogged)
		loggedMessage += "\t " + msg + "\n";

	if (messageSeverity & eError)
		OWC::Log<Critical>("Vulkan Validation Layer:\n{}", loggedMessage);
	else if (messageSeverity & eWarning)
		OWC::Log<Warn>("Vulkan Validation Layer:\n{}", loggedMessage);
	else
		OWC::Log<Trace>("Vulkan Validation Layer:\n{}", loggedMessage);
}

static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugMessageFunc( // TODO: add objects info logging and add auto flush after certain amount of messages or time
	vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
	vk::DebugUtilsMessageTypeFlagsEXT messageTypes,
	vk::DebugUtilsMessengerCallbackDataEXT const* pCallbackData,
	void* /*pUserData*/)
{
	static std::mutex s_Mutex;
	static std::vector<std::string> s_MessagesLogged;
	static OWC::i32 lastMessageID = std::numeric_limits<OWC::i32>::max();
	static vk::DebugUtilsMessageSeverityFlagBitsEXT lastMessageSeverity{ 0 };
	static bool firstMessage = true;

	if (pCallbackData == nullptr)
	{
		const std::scoped_lock lock(s_Mutex);

		if (s_MessagesLogged.empty())
			return vk::False;

		PrintVulkanDebugMessages(lastMessageSeverity, s_MessagesLogged);
		s_MessagesLogged.clear();
		lastMessageID = std::numeric_limits<OWC::i32>::max();
		lastMessageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT{ 0 };
		firstMessage = true;
		return vk::False;
	}

	std::string str = std::format(
		"{} {}: {}",
		pCallbackData->pMessageIdName,
		vk::to_string(messageTypes),
		pCallbackData->pMessage ? pCallbackData->pMessage : "NULL"
	);

	if (pCallbackData->queueLabelCount > 0)
	{
		str += "\n\t Queue Labels:";
		for (OWC::u32 i = 0; i < pCallbackData->queueLabelCount; i++)
		{
			str += std::format("\n\t\t labelName = <{}>",
				pCallbackData->pQueueLabels[i].pLabelName ? pCallbackData->pQueueLabels[i].pLabelName : "NULL");
		}
	}
	if (pCallbackData->cmdBufLabelCount > 0)
	{
		str += "\n\t CommandBuffer Labels:";
		for (OWC::u32 i = 0; i < pCallbackData->cmdBufLabelCount; i++)
		{
			str += std::format("\n\t\t labelName = <{}>",
				pCallbackData->pCmdBufLabels[i].pLabelName ? pCallbackData->pCmdBufLabels[i].pLabelName : "NULL");
		}
	}
//	if (pCallbackData->objectCount > 0 /* && !std::string("NULL").compare(pCallbackData->pObjects[0].pObjectName) */)
//	{
//		str += "\n\t Objects:";
//		for (u32 i = 0; i < pCallbackData->objectCount; i++)
//		{
//			str += std::format(
//				"\n\t\t objectName = <{}>"
//				"\n\t\t objectType = {}",
//				pCallbackData->pObjects[i].pObjectName ? pCallbackData->pObjects[i].pObjectName : "NULL",
//				vk::to_string(pCallbackData->pObjects[i].objectType)
//			);
//		}
//	}

	// leave the lock as late as possible
	std::lock_guard lock(s_Mutex);
	if (pCallbackData->messageIdNumber == lastMessageID && messageSeverity == lastMessageSeverity)
		s_MessagesLogged.emplace_back(std::move(str));
	else if (firstMessage)
	{
		s_MessagesLogged.emplace_back(std::move(str));

		if (messageSeverity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
		{
			PrintVulkanDebugMessages(messageSeverity, s_MessagesLogged);
			s_MessagesLogged.clear();
		}
		else
		{
			lastMessageID = pCallbackData->messageIdNumber;
			lastMessageSeverity = messageSeverity;
			firstMessage = false;
		}
	}
	else
	{
		PrintVulkanDebugMessages(lastMessageSeverity, s_MessagesLogged);
		s_MessagesLogged.clear();
		s_MessagesLogged.emplace_back(std::move(str));
		if (messageSeverity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
		{
			// flush immediately on error messages
			PrintVulkanDebugMessages(messageSeverity, s_MessagesLogged);
			s_MessagesLogged.clear();
			lastMessageID = std::numeric_limits<OWC::i32>::max();
			lastMessageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT{ 0 };
			firstMessage = true;
		}
		else
		{
			lastMessageID = pCallbackData->messageIdNumber;
			lastMessageSeverity = messageSeverity;
		}
	}

	return vk::False;
}
#endif

namespace OWC::Graphics
{
	static constexpr std::array g_DeviceExtensions = {
#if defined(_WIN32) || defined(_WIN64)
		vk::EXTPageableDeviceLocalMemoryExtensionName,
		vk::EXTMemoryPriorityExtensionName,
#endif
		vk::KHRSwapchainExtensionName,
		vk::KHRAccelerationStructureExtensionName,
		vk::KHRRayTracingPipelineExtensionName,
		vk::KHRBufferDeviceAddressExtensionName,
		vk::KHRDeferredHostOperationsExtensionName,
		vk::KHRShaderNonSemanticInfoExtensionName,
		vk::KHRRayQueryExtensionName,
		vk::KHRRayTracingMaintenance1ExtensionName,
		vk::KHRRayTracingPositionFetchExtensionName,
		vk::KHRComputeShaderDerivativesExtensionName,
	};


	static constexpr std::array g_DeviceExtensionsWithSER = {
#if defined(_WIN32) || defined(_WIN64)
		vk::EXTPageableDeviceLocalMemoryExtensionName,
		vk::EXTMemoryPriorityExtensionName,
#endif
		vk::KHRSwapchainExtensionName,
		vk::KHRAccelerationStructureExtensionName,
		vk::KHRRayTracingPipelineExtensionName,
		vk::KHRBufferDeviceAddressExtensionName,
		vk::KHRDeferredHostOperationsExtensionName,
		vk::KHRShaderNonSemanticInfoExtensionName,
		vk::KHRRayQueryExtensionName,
		vk::KHRRayTracingMaintenance1ExtensionName,
		vk::KHRRayTracingPositionFetchExtensionName,
		vk::KHRComputeShaderDerivativesExtensionName,
		vk::EXTRayTracingInvocationReorderExtensionName,
	};

	VulkanContext::VulkanContext(SDL_Window& windowHandle, const WindowProperties& properties)
		 : m_WindowProperties(properties)
	{
		VULKAN_HPP_DEFAULT_DISPATCHER.init();
		VulkanCore::Init();

		StartInstance();
#ifndef DIST
		EnableVulkanDebugging();
#endif
		SurfaceInit(windowHandle);
		SelectPhysicalDevice();
		FindQueueFamilies();
		CreateLogicalDevice();
		GetAndStoreGlobalQueueFamilies();
		CreateSwapchain(&windowHandle);
		CreateCommandPools();
		WriteCommandBuffers();
		CreateVulkanMemoryAllocator();

		SwapPresentImage();

#ifndef DIST 
		// flush any logged messages during initialization
		debugMessageFunc(
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo,
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral,
			nullptr,
			nullptr
		);
#endif
	}

	VulkanContext::~VulkanContext()
	{
		WaitForIdle();
		auto& finishingFuncs = VulkanCore::GetEndOfFrameCleanUp();
		for (auto& frame : finishingFuncs)
		{
			for (auto& func : frame)
				func();
			frame.clear();
		}
		finishingFuncs.clear();
		m_EndOfFrameFences.clear();

		VulkanCore::DestroySemaphores();

#ifndef DIST
		// flush any remaining logged messages before destroying the debug messenger
		debugMessageFunc(
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo,
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral,
			nullptr,
			nullptr
		);
#endif

		m_BeginRenderCmdBuf.clear();
		m_EndRenderCmdBuf.clear();

		VulkanCore::Shutdown();
	}

	void VulkanContext::FinishRender()
	{
		auto& vkCore = VulkanCore::GetInstance();
		const auto& device = vkCore.GetDevice();

		if (!m_IsMinimized)
		{
			std::array<std::string_view, 1> semaphoreNames = { "RenderFinished" };
			auto semaphores = VulkanCore::GetSemaphoresFromNames(semaphoreNames);

			const auto submitInfo = vk::SubmitInfo()
				.setSignalSemaphores(semaphores)
				.setCommandBuffers(*m_EndRenderCmdBuf[vkCore.GetCurrentFrameIndex()]);

			if (const auto fenceResetResult = device.resetFences(*m_EndOfFrameFences[vkCore.GetCurrentFrameIndex()]); !fenceResetResult)
				Log<LogLevel::Critical>("Failed to reset fence. Error: {}", vk::to_string(fenceResetResult.error()));
			if (const auto submitResult = vkCore.GetGraphicsQueue().submit(submitInfo, *m_EndOfFrameFences[vkCore.GetCurrentFrameIndex()]); !submitResult)
				Log<LogLevel::Critical>("Failed to submit command buffer. Error: {}", vk::to_string(submitResult.error()));

			if (auto indices = static_cast<u32>(vkCore.GetCurrentFrameIndex()); VulkanCore::GetInstance().GetPresentQueue().presentKHR(
				vk::PresentInfoKHR()
				.setSwapchains(*vkCore.GetSwapchain())
				.setSwapchainCount(1)
				.setImageIndices(indices)
				.setWaitSemaphores(semaphores)
			) != vk::Result::eSuccess)
				m_SwapChainNeedsRecreation = true;
		}
	}

	void VulkanContext::SwapPresentImage()
	{
		if (m_IsMinimized) return;

		auto& vkCore = VulkanCore::GetInstance();

		if (m_SwapChainNeedsRecreation)
		{
			RecreateVulkanSwapchain();
			RewriteCommandBuffers();
			m_SwapChainNeedsRecreation = false;
		}

		std::vector<vk::raii::Semaphore> semaphores{};
		semaphores.reserve(2);

		auto currentFrameImageAcquired = vkCore.GetDevice().createSemaphore(vk::SemaphoreCreateInfo());
		if (!currentFrameImageAcquired)
			Log<LogLevel::Critical>("Failed to create semaphore for acquiring next image from swapchain: {}", vk::to_string(currentFrameImageAcquired.error()));

		auto result = vkCore.GetDevice().acquireNextImage2KHR(vk::AcquireNextImageInfoKHR()
			.setSwapchain(vkCore.GetSwapchain())
			.setSemaphore(currentFrameImageAcquired.value())
//			.setTimeout(16'666)
			.setTimeout(std::numeric_limits<u64>::max())
			.setDeviceMask(1)
		);
		semaphores.emplace_back(std::move(currentFrameImageAcquired.value()));
		uSize semaphoreIndex = 0;

		if (result.result == vk::Result::eErrorOutOfDateKHR)
		{
			RecreateVulkanSwapchain();
			RewriteCommandBuffers();
			currentFrameImageAcquired = vkCore.GetDevice().createSemaphore(vk::SemaphoreCreateInfo());
			if (!currentFrameImageAcquired)
				Log<LogLevel::Critical>("Failed to create semaphore for acquiring next image from swapchain: {}", vk::to_string(currentFrameImageAcquired.error()));

			result = vkCore.GetDevice().acquireNextImage2KHR(vk::AcquireNextImageInfoKHR()
				.setSwapchain(vkCore.GetSwapchain())
				.setSemaphore(currentFrameImageAcquired.value())
//				.setTimeout(16'666)
				.setTimeout(std::numeric_limits<u64>::max())
				.setDeviceMask(1)
			);

			if (result.result != vk::Result::eErrorOutOfDateKHR)
			{
				semaphores.emplace_back(std::move(currentFrameImageAcquired.value()));
				semaphoreIndex = 1;
			}
		}

		if (result.result == vk::Result::eSuboptimalKHR)
			m_SwapChainNeedsRecreation = true;
		else if (result.result != vk::Result::eSuccess)
			Log<LogLevel::Critical>("Failed to acquire next image from swapchain: {}", vk::to_string(result.result));

		// this should never happen since acquireNextImage2KHR should return an error if the index is out of bounds, but just in case
		if (result.value >= vkCore.GetSwapchainImageViews().size())
			Log<LogLevel::Critical>("Acquired image index {} is out of bounds for swapchain image views size {}", result.value, vkCore.GetSwapchainImageViews().size());

		VulkanCore::SetPreviousFrameIndex(vkCore.GetCurrentFrameIndex());
		VulkanCore::SetCurrentFrameIndex(result.value);

		if (const auto fenceResult = vkCore.GetDevice().waitForFences(*m_EndOfFrameFences[vkCore.GetCurrentFrameIndex()], vk::True, std::numeric_limits<u32>::max()); fenceResult != vk::Result::eSuccess)
			Log<LogLevel::Critical>("Failed to wait for render finished fence. Error: {}", vk::to_string(fenceResult));

		auto& endOfFrameFuncs = VulkanCore::GetEndOfFrameCleanUp()[vkCore.GetCurrentFrameIndex()];
		for (auto& func : endOfFrameFuncs)
			func();
		endOfFrameFuncs.clear();

		static constexpr std::array imageReadyName = { std::string_view{ "ImageReady" }, };
		auto imageReady = VulkanCore::GetSemaphoresFromNames(imageReadyName)[0];

		vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		const auto submitInfo = vk::SubmitInfo()
			.setWaitSemaphores(*semaphores[semaphoreIndex])
			.setSignalSemaphores(imageReady)
			.setCommandBuffers(*m_BeginRenderCmdBuf[vkCore.GetCurrentFrameIndex()])
			.setWaitDstStageMask(waitDestinationStageMask);

		if (const auto result2 = vkCore.GetGraphicsQueue().submit(submitInfo); !result2)
			Log<LogLevel::Critical>("Failed to submit command buffer for acquiring next image from swapchain: {}", vk::to_string(result2.error()));
		VulkanCore::AddVulkanEndOfFrameCleanUpFunction([temp = std::move(semaphores)](){});
	}

	void VulkanContext::WaitForIdle()
	{
		if (const auto result = VulkanCore::GetInstance().GetDevice().waitIdle(); !result)
			Log<LogLevel::Critical>("Failed to wait for idle: {}", vk::to_string(result.error()));
	}

#ifndef DIST
	void VulkanContext::FlushValidationMessages()
	{
		debugMessageFunc(
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo,
			vk::DebugUtilsMessageTypeFlagsEXT(),
			nullptr,
			nullptr
		);
	}
#endif

	void VulkanContext::StartInstance()
	{
		std::vector<const char*> extensions;
		{
			u32 numberOfSDLExtensions = 0;
			const auto *const extensionsTemp = SDL_Vulkan_GetInstanceExtensions(&numberOfSDLExtensions);

			if constexpr (!IsDistributionMode()) // +3 for debug utils and get physical device properties 2 and surface extensions
				extensions.reserve(static_cast<uSize>(numberOfSDLExtensions) + 4);
			else // +2 for get physical device properties 2 and surface extensions
				extensions.reserve(static_cast<uSize>(numberOfSDLExtensions) + 3);

			for (uSize i = 0; i < numberOfSDLExtensions; i++)
				extensions.emplace_back(extensionsTemp[i]);
		}

		const auto instanceExtensionProperties = vk::enumerateInstanceExtensionProperties();

		if (!instanceExtensionProperties)
			Log<LogLevel::Critical>("Failed to enumerate Vulkan instance extension properties: {}", vk::to_string(instanceExtensionProperties.error()));

		extensions.emplace_back(vk::KHRGetSurfaceCapabilities2ExtensionName);

		vk::InstanceCreateInfo createInfo;
		
		std::vector<const char*> validationLayers;
#ifndef DIST
		extensions.emplace_back(vk::EXTDebugUtilsExtensionName);

		validationLayers.push_back("VK_LAYER_KHRONOS_validation");
		createInfo.setEnabledLayerCount(static_cast<u32>(validationLayers.size()));
		createInfo.setPpEnabledLayerNames(validationLayers.data());

		std::array validationFeaturesData = {
			vk::ValidationFeatureEnableEXT::eDebugPrintf
		};
		const auto validationFeatures = vk::ValidationFeaturesEXT()
			.setEnabledValidationFeatures(validationFeaturesData);
		createInfo.setPNext(&validationFeatures);
#endif

		if (const auto [extensionsAvailable, missingExtension] = IsExtensionAvailable(instanceExtensionProperties.value(), extensions); !extensionsAvailable)
			Log<LogLevel::Critical>("Vulkan instance is missing required extension: {}", missingExtension);

		if (IsExtensionAvailable(instanceExtensionProperties.value(), vk::EXTSwapchainColorSpaceExtensionName))
			extensions.emplace_back(vk::EXTSwapchainColorSpaceExtensionName);

		constexpr auto appInfo = vk::ApplicationInfo()
			.setPApplicationName("OOPWithCpp Application")
			.setApplicationVersion(VK_MAKE_VERSION(0, 0, 1))
			.setPEngineName("OOPWithCpp Engine")
			.setEngineVersion(VK_MAKE_VERSION(0, 0, 1))
			.setApiVersion(g_VulkanVersion);

		createInfo
			.setEnabledExtensionCount(static_cast<u32>(extensions.size()))
			.setPpEnabledExtensionNames(extensions.data())
			.setPApplicationInfo(&appInfo);

		const auto& vkCore = VulkanCore::GetInstance();

		auto instance = vkCore.GetVKContext().createInstance(createInfo);
		if (!instance)
			Log<LogLevel::Critical>("Failed to create Vulkan instance: {}", vk::to_string(instance.error()));

		VULKAN_HPP_DEFAULT_DISPATCHER.init(*instance.value());
        VulkanCore::SetInstance(std::move(instance).value());
	}

#ifndef DIST
	void VulkanContext::EnableVulkanDebugging()
	{
		const auto& vkInstance = VulkanCore::GetInstance().GetVKInstance();

		static constexpr auto debugUtilsCreateInfo = vk::DebugUtilsMessengerCreateInfoEXT()
			.setMessageSeverity(
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose |
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo |
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
			).setMessageType(
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
			vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
			vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation
			).setPfnUserCallback(debugMessageFunc);

		auto debugCallback = vkInstance.createDebugUtilsMessengerEXT(debugUtilsCreateInfo);

		if (!debugCallback)
			Log<LogLevel::Critical>("Failed to create Vulkan debug callback: {}", vk::to_string(debugCallback.error()));

		VulkanCore::SetDebugCallback(std::move(debugCallback).value());
	}
#endif

	void VulkanContext::SurfaceInit(SDL_Window& windowHandle)
	{
		const auto& vkCore = VulkanCore::GetInstance();

		VkSurfaceKHR surface{};
		SDL_Vulkan_CreateSurface(&windowHandle, *VulkanCore::GetInstance().GetVKInstance(), nullptr, &surface);

		vk::raii::SurfaceKHR raiiSurface(vkCore.GetVKInstance(), surface);
		VulkanCore::SetSurface(std::move(raiiSurface));
	}

	void VulkanContext::SelectPhysicalDevice()
	{
		const auto& vkCore = VulkanCore::GetInstance();
		const auto& vkInstance = vkCore.GetVKInstance();

		const auto physicalDevices = vkInstance.enumeratePhysicalDevices();

		if (!physicalDevices)
			Log<LogLevel::Critical>("Failed to find GPUs with Vulkan support. Error: {}", vk::to_string(physicalDevices.error()));

		u32 highestScore = 0;
		for (const auto& devices = physicalDevices.value(); const auto& device : devices)
		{
			if (const auto [isSuitable, score, supportedExtensions] = IsPhysicalDeviceSuitable(device);
				isSuitable && score > highestScore)
			{
				highestScore = score;
				VulkanCore::SetPhysicalDevice(device);
				const bool extensionsAvailable = IsExtensionAvailable(supportedExtensions, vk::EXTRayTracingInvocationReorderExtensionName);
				VulkanCore::SetSERSupport(extensionsAvailable);
			}
		}

		if (const auto pDevice = VulkanCore::GetInstance().GetPhysicalDev(); pDevice == nullptr)
			Log<LogLevel::Critical>("Failed to find a suitable GPU");
		else
		{
			auto chain = pDevice.getProperties2<
				vk::PhysicalDeviceProperties2,
				vk::PhysicalDeviceRayTracingPipelinePropertiesKHR,
				vk::PhysicalDeviceAccelerationStructurePropertiesKHR>();

			const auto& deviceProperties = chain.get<vk::PhysicalDeviceProperties2>().properties;

			Log<LogLevel::Trace>("Vulkan Physical Device Selection:\n\tHighest Score: {}\n\tHas SER Support: {}\nSelected GPU: {} (ID: {}, GPU Type: {})",
				highestScore,
				VulkanCore::GetInstance().HasSERSupport() ? "Yes" : "No",
				std::string_view(deviceProperties.deviceName.data(), ::OWC::strnlen_s(deviceProperties.deviceName.data(), deviceProperties.deviceName.size())),
				deviceProperties.deviceID,
				vk::to_string(deviceProperties.deviceType));
			Log<LogLevel::NewLine>();

			VulkanCore::SetPhysicalDeviceProps(deviceProperties);

			VulkanCore::SetRTPhysicalDeviceProperties(
				chain.get<vk::PhysicalDeviceRayTracingPipelinePropertiesKHR>(),
				chain.get<vk::PhysicalDeviceAccelerationStructurePropertiesKHR>()
				);
		}
	}

	std::tuple<bool, u32, std::vector<vk::ExtensionProperties>> VulkanContext::IsPhysicalDeviceSuitable(const vk::PhysicalDevice& device)
	{
		u32 score = 0;
		const auto deviceProperties = device.getProperties2().properties;
		auto supportedExtensions = device.enumerateDeviceExtensionProperties();
		if (!supportedExtensions)
		{
			Log<LogLevel::Warn>("Failed to enumerate Vulkan device ({}): extension properties: {}",
				std::string_view(deviceProperties.deviceName.data(), ::OWC::strnlen_s(deviceProperties.deviceName.data(), deviceProperties.deviceName.size())),
				vk::to_string(supportedExtensions.error()));
			return { false, 0, {} };
		}

		if (deviceProperties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu)
			score += 1000;

		score += deviceProperties.limits.maxImageDimension2D;

		if (const auto [extensionsAvailable, missingExtension] = IsExtensionAvailable(supportedExtensions.value(), g_DeviceExtensions); !extensionsAvailable)
		{
			Log<LogLevel::Warn>("Physical device {} is missing required extension: {}",
				std::string_view(deviceProperties.deviceName.data(), ::OWC::strnlen_s(deviceProperties.deviceName.data(), deviceProperties.deviceName.size())),
				missingExtension);
			return { false, 0, {} };
		}

		return { true, score, std::move(supportedExtensions).value() };
	}

	void VulkanContext::FindQueueFamilies()
	{
		const auto queueFamilies = VulkanCore::GetInstance().GetPhysicalDev().getQueueFamilyProperties();
		constexpr auto indexMax = std::numeric_limits<u32>::max();

		for (u32 i = 0; i < static_cast<u32>(queueFamilies.size()); i++) // try to find all queue families in one loop and have different queue families if possible
		{
			OWC::Log<OWC::LogLevel::Trace>(
				"Queue Family {}: {} queues, flags: {}, present supported: {}",
				i,
				queueFamilies[i].queueCount,
				vk::to_string(queueFamilies[i].queueFlags),
				static_cast<bool>(VulkanCore::GetInstance().GetPhysicalDev().getSurfaceSupportKHR(
					i,
					VulkanCore::GetInstance().GetSurface()
				))
			);

			if (m_QueueFamilyIndices.PresentFamily == indexMax &&
				VulkanCore::GetInstance().GetPhysicalDev().getSurfaceSupportKHR(i, VulkanCore::GetInstance().GetSurface()))
				m_QueueFamilyIndices.PresentFamily = i;

			if (m_QueueFamilyIndices.GraphicsFamily == indexMax && (queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics) == vk::QueueFlagBits::eGraphics)
				m_QueueFamilyIndices.GraphicsFamily = i;

			// prefer a dedicated compute queue family
			else if (m_QueueFamilyIndices.ComputeFamily == indexMax && (queueFamilies[i].queueFlags & vk::QueueFlagBits::eCompute) == vk::QueueFlagBits::eCompute)
				m_QueueFamilyIndices.ComputeFamily = i;

			// prefer a dedicated transfer queue family
			else if (m_QueueFamilyIndices.TransferFamily == indexMax && (queueFamilies[i].queueFlags & vk::QueueFlagBits::eTransfer) == vk::QueueFlagBits::eTransfer
				&& (queueFamilies[i].queueFlags & vk::QueueFlags(vk::QueueFlagBits::eGraphics | vk::QueueFlagBits::eCompute)) == vk::QueueFlags(0))
				m_QueueFamilyIndices.TransferFamily = i;

			// break early if all found
			if (m_QueueFamilyIndices.FoundAll())
				break;
		}

		CheckQueueFamilyValidity(queueFamilies);

		Log<LogLevel::Debug>("Vulkan Queue Families found:");
		Log<LogLevel::Debug>(" Present Queue Family Index: {}", m_QueueFamilyIndices.PresentFamily);
		Log<LogLevel::Debug>(" Graphics Queue Family Index: {}", m_QueueFamilyIndices.GraphicsFamily);
		Log<LogLevel::Debug>(" Compute Queue Family Index: {}", m_QueueFamilyIndices.ComputeFamily);
		Log<LogLevel::Debug>(" Transfer Queue Family Index: {}", m_QueueFamilyIndices.TransferFamily);
		Log<LogLevel::NewLine>();
	}

	void VulkanContext::CheckQueueFamilyValidity(const std::vector<vk::QueueFamilyProperties>& queueFamilies)
	{
		constexpr auto indexMax = std::numeric_limits<u32>::max();

		std::map<u32, u32> numberOfUsesPerQueueFamily;
		for (const auto& index : { m_QueueFamilyIndices.PresentFamily, m_QueueFamilyIndices.GraphicsFamily, m_QueueFamilyIndices.ComputeFamily, m_QueueFamilyIndices.TransferFamily })
		{
			if (index == indexMax)
				continue;

			if (!numberOfUsesPerQueueFamily.contains(index))
				numberOfUsesPerQueueFamily[index] = 1;
			// no need for else as there will only be one per family index at this point
		}

		if (m_QueueFamilyIndices.PresentFamily == indexMax)
			Log<LogLevel::Critical>("Failed to find a valid present queue family index");
		else if (m_QueueFamilyIndices.GraphicsFamily == indexMax)
			Log<LogLevel::Critical>("Failed to find a valid graphics queue family index");
		else if (m_QueueFamilyIndices.ComputeFamily == indexMax) // check if compute queue family is found, otherwise find any even if it shares with others
		{
			Log<LogLevel::Warn>("Failed to find a unique compute queue family index, any compute queue will be searched for now");

			for (u32 i = 0; i < static_cast<u32>(queueFamilies.size()); i++)
				if ((queueFamilies[i].queueFlags & vk::QueueFlagBits::eCompute) == vk::QueueFlagBits::eCompute &&
					queueFamilies[i].queueCount > numberOfUsesPerQueueFamily[i]
					)
				{
					m_QueueFamilyIndices.ComputeFamily = i;
					numberOfUsesPerQueueFamily[i]++;
					break;
				}
		}

		if (m_QueueFamilyIndices.ComputeFamily == indexMax)
			Log<LogLevel::Critical>("Failed to find a valid compute queue family index");
		else if (m_QueueFamilyIndices.TransferFamily == indexMax) // check if transfer queue family is found, otherwise find any even if it shares with others
		{
			Log<LogLevel::Trace>("Failed to find a unique transfer queue family index, any transfer queue will be searched for now");

			for (u32 i = 0; i < static_cast<u32>(queueFamilies.size()); i++)
				if ((queueFamilies[i].queueFlags & vk::QueueFlagBits::eTransfer) == vk::QueueFlagBits::eTransfer &&
					queueFamilies[i].queueCount > numberOfUsesPerQueueFamily[i]
					)
				{
					m_QueueFamilyIndices.TransferFamily = i;
					break;
				}
		}

		// if still not found, use graphics queue family
		if (m_QueueFamilyIndices.TransferFamily == indexMax)
		{
			Log<LogLevel::Trace>("Failed to find a transfer queue bit in any family index, graphics queue family will be used implicitly instead");
			m_QueueFamilyIndices.TransferFamily = m_QueueFamilyIndices.GraphicsFamily;
		}
	}

	void VulkanContext::GetAndStoreGlobalQueueFamilies() const
	{
		std::map<u32, u32> queueFamilyUsageCount;

		auto l_getQueue = [&](const u32 familyIndex) -> vk::raii::Queue {
			if (!queueFamilyUsageCount.contains(familyIndex))
				queueFamilyUsageCount[familyIndex] = 0;

			return VulkanCore::GetInstance().GetDevice().getQueue(familyIndex, queueFamilyUsageCount[familyIndex]++);
		};
		
		VulkanCore::SetGraphicsQueue(l_getQueue(m_QueueFamilyIndices.GraphicsFamily));
		VulkanCore::SetComputeQueue(l_getQueue(m_QueueFamilyIndices.ComputeFamily));
		VulkanCore::SetTransferQueue(l_getQueue(m_QueueFamilyIndices.TransferFamily));

		if (queueFamilyUsageCount.contains(m_QueueFamilyIndices.PresentFamily))
			VulkanCore::SetPresentQueue(
				VulkanCore::GetInstance().GetDevice().getQueue(m_QueueFamilyIndices.PresentFamily, 0)
			);
		else
			VulkanCore::SetPresentQueue(l_getQueue(m_QueueFamilyIndices.PresentFamily));

		VulkanCore::SetQueueFamilyIndexes(
			m_QueueFamilyIndices.GraphicsFamily,
			m_QueueFamilyIndices.ComputeFamily,
			m_QueueFamilyIndices.TransferFamily,
			m_QueueFamilyIndices.PresentFamily
			);
	}

	void VulkanContext::CreateLogicalDevice()
	{
		std::map<u32, std::pair<u32, std::vector<f32>>> uniqueQueueFamiliesMap;

		for (const auto& index : { m_QueueFamilyIndices.GraphicsFamily, m_QueueFamilyIndices.ComputeFamily, m_QueueFamilyIndices.TransferFamily })
		{
			if (!uniqueQueueFamiliesMap.contains(index))
				uniqueQueueFamiliesMap[index].first = 1;
			else
				uniqueQueueFamiliesMap[index].first++;

			uniqueQueueFamiliesMap[index].second.push_back(1.0f);
		}

		// ensure present family is also included if it is in its own queue family
		if (!uniqueQueueFamiliesMap.contains(m_QueueFamilyIndices.PresentFamily))
		{
			uniqueQueueFamiliesMap[m_QueueFamilyIndices.PresentFamily].first = 1;
			uniqueQueueFamiliesMap[m_QueueFamilyIndices.PresentFamily].second.push_back(1.0f);
		}

		std::vector<vk::DeviceQueueCreateInfo> deviceQueueCreateInfos;
		deviceQueueCreateInfos.reserve(uniqueQueueFamiliesMap.size());

		for (const auto& [familyIndex, familyData] : uniqueQueueFamiliesMap)
			deviceQueueCreateInfos.emplace_back(
				vk::DeviceQueueCreateInfo()
				.setQueueFamilyIndex(familyIndex)
				.setQueueCount(familyData.first)
				.setPQueuePriorities(familyData.second.data())
			);

		auto memoryPriorityFeature = vk::PhysicalDeviceMemoryPriorityFeaturesEXT()
			.setPNext(nullptr)
			.setMemoryPriority(vk::True);

		auto pageableDeviceLocalMemoryFeature = vk::PhysicalDevicePageableDeviceLocalMemoryFeaturesEXT()
			.setPNext(&memoryPriorityFeature)
			.setPageableDeviceLocalMemory(vk::True);

		auto shaderObjectFeature = vk::PhysicalDeviceShaderObjectFeaturesEXT()
			.setPNext(&pageableDeviceLocalMemoryFeature)
			.setShaderObject(vk::True);

		auto shaderExecutionReordering = vk::PhysicalDeviceRayTracingInvocationReorderFeaturesEXT()
			.setPNext(&shaderObjectFeature)
			.setRayTracingInvocationReorder(VulkanCore::GetInstance().HasSERSupport() ? vk::True : vk::False);

		auto rayTracingPositionFetch = vk::PhysicalDeviceRayTracingPositionFetchFeaturesKHR()
			.setPNext(&shaderExecutionReordering)
			.setRayTracingPositionFetch(vk::True);

		auto rayTracingMaintenance1 = vk::PhysicalDeviceRayTracingMaintenance1FeaturesKHR()
			.setPNext(&rayTracingPositionFetch)
			.setRayTracingMaintenance1(vk::True);

		auto rayQueryFeature = vk::PhysicalDeviceRayQueryFeaturesKHR()
			.setPNext(&rayTracingMaintenance1)
			.setRayQuery(vk::True);

		auto accelerationStructureFeature = vk::PhysicalDeviceAccelerationStructureFeaturesKHR()
			.setPNext(&rayQueryFeature)
			.setAccelerationStructure(vk::True);

		auto rayTracingPipelineFeature = vk::PhysicalDeviceRayTracingPipelineFeaturesKHR()
			.setPNext(&accelerationStructureFeature)
			.setRayTracingPipeline(vk::True)
			.setRayTraversalPrimitiveCulling(vk::True);

		auto swapchainMaintenance1Feature = vk::PhysicalDeviceSwapchainMaintenance1FeaturesKHR()
			.setPNext(&rayTracingPipelineFeature)
			.setSwapchainMaintenance1(vk::True);

		auto computeShaderDerivativesFeature = vk::PhysicalDeviceComputeShaderDerivativesFeaturesKHR()
			.setPNext(&swapchainMaintenance1Feature)
			.setComputeDerivativeGroupQuads(vk::True); // required by NRD shaders (SPV_KHR_compute_shader_derivatives)

		auto vulkan14features = vk::PhysicalDeviceVulkan14Features()
			.setMaintenance5(vk::True)
			.setDynamicRenderingLocalRead(vk::True)
			.setPushDescriptor(vk::True)
			.setPNext(&computeShaderDerivativesFeature);

		auto vulkan13features = vk::PhysicalDeviceVulkan13Features()
			.setPNext(&vulkan14features)
			.setSynchronization2(vk::True)
			.setDynamicRendering(vk::True)
			.setShaderDemoteToHelperInvocation(vk::True);

		auto vulkan12features = vk::PhysicalDeviceVulkan12Features()
			.setPNext(&vulkan13features)
			.setScalarBlockLayout(vk::True)
			.setShaderFloat16(vk::True)
			.setBufferDeviceAddress(vk::True)
			.setRuntimeDescriptorArray(vk::True)
			.setDescriptorBindingPartiallyBound(vk::True)
			.setDescriptorBindingVariableDescriptorCount(vk::True)
			.setShaderSampledImageArrayNonUniformIndexing(vk::True)
			.setShaderStorageBufferArrayNonUniformIndexing(vk::True)
			.setShaderUniformBufferArrayNonUniformIndexing(vk::True)
			.setDrawIndirectCount(vk::True);

		auto Vulkan11features = vk::PhysicalDeviceVulkan11Features()
			.setPNext(&vulkan12features)
			.setShaderDrawParameters(vk::True);

		auto enabledFeatures = vk::PhysicalDeviceFeatures2()
			.setPNext(&Vulkan11features)
			.setFeatures(vk::PhysicalDeviceFeatures()
				.setSamplerAnisotropy(vk::True)
				.setSampleRateShading(vk::True)
				.setFillModeNonSolid(vk::True)
				.setWideLines(vk::True)
				.setPipelineStatisticsQuery(vk::True)
				.setShaderInt16(vk::True)
				.setShaderInt64(vk::True)
				.setFragmentStoresAndAtomics(vk::True)
				.setShaderImageGatherExtended(vk::True)
				.setMultiDrawIndirect(vk::True)
				.setDrawIndirectFirstInstance(vk::True)); // firstInstance carries the draw index (SV_VulkanInstanceID in GBuffer.slang)

		auto deviceCreateInfo = vk::DeviceCreateInfo()
			.setQueueCreateInfos(deviceQueueCreateInfos)
			.setPNext(&enabledFeatures);

		if (VulkanCore::GetInstance().HasSERSupport())
			deviceCreateInfo.setPEnabledExtensionNames(g_DeviceExtensionsWithSER);
		else
			deviceCreateInfo.setPEnabledExtensionNames(g_DeviceExtensions);

		auto device = VulkanCore::GetInstance().GetPhysicalDev().createDevice(deviceCreateInfo);
		if (!device)
			Log<LogLevel::Critical>("Failed to create Vulkan logical device: {}", vk::to_string(device.error()));
		VulkanCore::SetDevice(std::move(device).value());

		m_QueueFamilyIndices.UniqueIndices.reserve(uniqueQueueFamiliesMap.size());
		for (const auto& familyIndex : std::views::keys(uniqueQueueFamiliesMap))
			m_QueueFamilyIndices.UniqueIndices.emplace_back(familyIndex);

		const auto& vkCore = VulkanCore::GetInstance();
		VULKAN_HPP_DEFAULT_DISPATCHER.init(*vkCore.GetDevice());
	}

	void VulkanContext::CreateSwapchain(SDL_Window* windowHandlePtr /*= nullptr*/)
	{
		if (m_IsMinimized)
			return;

		const auto& vkCore = VulkanCore::GetInstance();

		const auto surfaceFormatsResult = vkCore.GetPhysicalDev().getSurfaceFormatsKHR(vkCore.GetSurface());
		if (!surfaceFormatsResult)
			Log<LogLevel::Critical>("Failed to get surface formats for the swapchain: {}", vk::to_string(surfaceFormatsResult.error()));
		else if (surfaceFormatsResult.value().empty())
			Log<LogLevel::Critical>("Failed to find any surface formats for the swapchain");

		const auto& surfaceFormats = surfaceFormatsResult.value();
		vk::Format imageFormat = surfaceFormats[0].format == vk::Format::eUndefined ? vk::Format::eR8G8B8A8Unorm : surfaceFormats[0].format;
		vk::ColorSpaceKHR colourSpace = surfaceFormats[0].colorSpace;

		for (const auto& surfaceFormat : surfaceFormats)
			Log<LogLevel::Debug>("Vulkan Swapchain Surface Format supported: {}, colour space: {}", vk::to_string(surfaceFormat.format), vk::to_string(surfaceFormat.colorSpace));

		if (windowHandlePtr == nullptr)
			windowHandlePtr = &Application::GetInstance().GetWindow().GetSDLWindow();
		const SDL_PropertiesID wProps = SDL_GetWindowProperties(windowHandlePtr);
		const bool hdr = SDL_GetBooleanProperty(wProps, SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN, false);
		const float headroom = SDL_GetFloatProperty(wProps, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.0f);

		Renderer::SetHDR(false);
		if (hdr && headroom > 1.0f)
		{
			for (const auto& surfaceFormat : surfaceFormats)
			{
				if (surfaceFormat.format == vk::Format::eA2B10G10R10UnormPack32 && surfaceFormat.colorSpace == vk::ColorSpaceKHR::eHdr10St2084EXT)
				{
					imageFormat = surfaceFormat.format;
					colourSpace = surfaceFormat.colorSpace;
					Renderer::SetHDR(true);
					break;
				}
			}
		}

		VulkanCore::SetSwapchainImageFormat(imageFormat);

		Log<LogLevel::Debug>("Vulkan Swapchain Surface Format selected:");
		Log<LogLevel::Debug>(" Format: {}", vk::to_string(vkCore.GetSwapchainImageFormat()));
		Log<LogLevel::Debug>(" Color Space: {}", vk::to_string(colourSpace));

		const vk::PhysicalDeviceSurfaceInfo2KHR surfaceInfo(*vkCore.GetSurface());
		const auto surfaceCapabilitiesResult = vkCore.GetPhysicalDev().getSurfaceCapabilities2KHR(surfaceInfo);
		if (!surfaceCapabilitiesResult)
			Log<LogLevel::Critical>("Failed to get surface capabilities for the swapchain: {}", vk::to_string(surfaceCapabilitiesResult.error()));
		const auto& surfaceCapabilities = surfaceCapabilitiesResult.value();
		if (surfaceCapabilities.surfaceCapabilities.currentExtent.width == 0 || surfaceCapabilities.surfaceCapabilities.currentExtent.height == 0)
			Log<LogLevel::Critical>("Failed to get valid surface extents for the swapchain");

		// SDL gives the actual window size, so we can use that directly
		vk::Extent2D swapchainExtent{};
		swapchainExtent.width = glm::max(glm::min(m_WindowProperties.PixelWidth, surfaceCapabilities.surfaceCapabilities.maxImageExtent.width), surfaceCapabilities.surfaceCapabilities.minImageExtent.width);
		swapchainExtent.height = glm::max(glm::min(m_WindowProperties.PixelHeight, surfaceCapabilities.surfaceCapabilities.maxImageExtent.height), surfaceCapabilities.surfaceCapabilities.minImageExtent.height);
		Log<LogLevel::Debug>("Vulkan Swapchain Surface Capabilities:");
		Log<LogLevel::Debug>(" Current Extent: {}x{}", swapchainExtent.width, swapchainExtent.height);

		const auto presentModeCompatibilities = vkCore.GetPhysicalDev().getSurfacePresentModesKHR(vkCore.GetSurface());

		if (!presentModeCompatibilities)
			Log<LogLevel::Critical>("Failed to get present modes for the swapchain: {}", vk::to_string(presentModeCompatibilities.error()));
		if (presentModeCompatibilities.value().empty())
			Log<LogLevel::Critical>("Failed to find any present modes for the swapchain");

		Log<LogLevel::Debug>("Vulkan Swapchain Present Modes supported:");
		for (const auto& presentModes = presentModeCompatibilities.value(); const auto& presentMode : presentModes)
			Log<LogLevel::Debug>(" {}", vk::to_string(presentMode));

		auto selectedPresentMode = vk::PresentModeKHR::eFifo; // guaranteed to be available
		// prefer mailbox present mode if available
		/*for (const auto& presentMode : presentModeCompatibilities)
			if (presentMode == vk::PresentModeKHR::eMailbox)
			{
				selectedPresentMode = presentMode;
				break;
			}*/

		Log<LogLevel::Debug>("Vulkan Swapchain Present Mode selected: {}", vk::to_string(selectedPresentMode));

		const vk::SurfaceTransformFlagBitsKHR preTransform = (surfaceCapabilities.surfaceCapabilities.supportedTransforms & vk::SurfaceTransformFlagBitsKHR::eIdentity)
			? vk::SurfaceTransformFlagBitsKHR::eIdentity
			: surfaceCapabilities.surfaceCapabilities.currentTransform;

		std::vector<u32> allUniqueQueuesIndices = vkCore.GetAllUniqueQueuesIndices();

		// Test for use of goto statement
		for (const auto& currentQueue : allUniqueQueuesIndices)
			if (currentQueue == m_QueueFamilyIndices.PresentFamily)
				goto PresentFound;

		allUniqueQueuesIndices.emplace_back(m_QueueFamilyIndices.PresentFamily);

		PresentFound:

		auto swapchainCreateInfo = vk::SwapchainCreateInfoKHR()
			.setSurface(vkCore.GetSurface())
			.setMinImageCount(std::max(surfaceCapabilities.surfaceCapabilities.minImageCount, 2u))
			.setImageFormat(vkCore.GetSwapchainImageFormat())
			.setImageColorSpace(colourSpace)
			.setImageExtent(swapchainExtent)
			.setImageArrayLayers(1)
			.setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
			.setImageSharingMode(vk::SharingMode::eConcurrent)
			.setQueueFamilyIndices(allUniqueQueuesIndices)
			.setPreTransform(preTransform)
			.setCompositeAlpha(vk::CompositeAlphaFlagBitsKHR::eOpaque)
			.setPresentMode(selectedPresentMode)
			.setClipped(vk::True);

		if (m_QueueFamilyIndices.UniqueIndices.size() > 1)
			swapchainCreateInfo
				.setImageSharingMode(vk::SharingMode::eConcurrent)
				.setQueueFamilyIndexCount(static_cast<u32>(m_QueueFamilyIndices.UniqueIndices.size()))
				.setPQueueFamilyIndices(m_QueueFamilyIndices.UniqueIndices.data())
				.setOldSwapchain(*vkCore.GetSwapchain());

		auto swapchain = vkCore.GetDevice().createSwapchainKHR(swapchainCreateInfo);
		if (!swapchain)
			Log<LogLevel::Critical>("Failed to create Vulkan swapchain: {}", vk::to_string(swapchain.error()));
		VulkanCore::SetSwapchain(std::move(swapchain).value());

		m_EndOfFrameFences.reserve(vkCore.GetSwapchainImages().size());
		for (uSize i = 0; i < vkCore.GetSwapchainImages().size(); i++)
		{
			auto fence = vkCore.GetDevice().createFence(vk::FenceCreateInfo().setFlags(vk::FenceCreateFlagBits::eSignaled));
			if (!fence)
				Log<LogLevel::Critical>("Failed to create end of frame fence {}: {}", i, vk::to_string(fence.error()));
			m_EndOfFrameFences.emplace_back(std::move(fence).value());
		}

		Log<LogLevel::Debug>("Vulkan Swapchain created with {} images", vkCore.GetSwapchainImages().size());

		for (const auto& image : vkCore.GetSwapchainImages())
			Log<LogLevel::Debug>(" Swapchain Image Handle: {}", static_cast<void*>(image));

		std::vector<vk::raii::ImageView> swapchainImageViews;
		swapchainImageViews.reserve(vkCore.GetSwapchainImages().size());

		for (uSize i = 0; i < vkCore.GetSwapchainImages().size(); i++)
		{
			const auto& image = vkCore.GetSwapchainImages()[i];

			auto imageViewCreateInfo = vk::ImageViewCreateInfo()
				.setImage(image)
				.setViewType(vk::ImageViewType::e2D)
				.setFormat(vkCore.GetSwapchainImageFormat())
				.setComponents(vk::ComponentMapping()
					.setR(vk::ComponentSwizzle::eIdentity)
					.setG(vk::ComponentSwizzle::eIdentity)
					.setB(vk::ComponentSwizzle::eIdentity)
					.setA(vk::ComponentSwizzle::eIdentity)
				).setSubresourceRange(
					vk::ImageSubresourceRange()
					.setAspectMask(vk::ImageAspectFlagBits::eColor)
					.setBaseMipLevel(0)
					.setLevelCount(1)
					.setBaseArrayLayer(0)
					.setLayerCount(1)
				);
			auto imageView = vkCore.GetDevice().createImageView(imageViewCreateInfo);
			if (!imageView)
				Log<LogLevel::Critical>("Failed to create image view for swapchain image {}: {}", i, vk::to_string(imageView.error()));
			swapchainImageViews.emplace_back(std::move(imageView).value());

			Log<LogLevel::Debug>(" Created image view for swapchain with handle {}", static_cast<void*>(*swapchainImageViews.back()));
		}
		VulkanCore::SetSwapchainImageViews(std::move(swapchainImageViews));

		Log<LogLevel::NewLine>();
		VulkanCore::GetEndOfFrameCleanUp().resize(vkCore.GetSwapchainImages().size());
	}

	void VulkanContext::CreateCommandPools() const
	{
		const auto& vkCore = VulkanCore::GetInstance();

		auto result = vkCore.GetDevice().createCommandPool(
			vk::CommandPoolCreateInfo()
			.setQueueFamilyIndex(m_QueueFamilyIndices.GraphicsFamily)
		);
		if (!result)
			Log<LogLevel::Critical>("Failed to create graphics command pool: {}", vk::to_string(result.error()));
		VulkanCore::SetGraphicsCommandPool(std::move(result).value());
		Log<LogLevel::Trace>("Created graphics command pool with handle {}", static_cast<void*>(*vkCore.GetGraphicsCommandPool()));

		result = VulkanCore::GetInstance().GetDevice().createCommandPool(
			vk::CommandPoolCreateInfo()
			.setQueueFamilyIndex(m_QueueFamilyIndices.ComputeFamily)
		);
		if (!result)
			Log<LogLevel::Critical>("Failed to create compute command pool: {}", vk::to_string(result.error()));

		VulkanCore::SetComputeCommandPool(std::move(result).value());
		Log<LogLevel::Trace>("Created compute command pool with handle {}", static_cast<void*>(*vkCore.GetComputeCommandPool()));

		result = VulkanCore::GetInstance().GetDevice().createCommandPool(
			vk::CommandPoolCreateInfo()
			.setQueueFamilyIndex(m_QueueFamilyIndices.GraphicsFamily)
			.setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer)
		);
		if (!result)
			Log<LogLevel::Critical>("Failed to create dynamic graphics command pool: {}", vk::to_string(result.error()));
		VulkanCore::SetDynamicGraphicsCommandPool(std::move(result).value());
		Log<LogLevel::Trace>("Created reusable graphics command pool with handle {}", static_cast<void*>(*vkCore.GetDynamicGraphicsCommandPool()));

		result = VulkanCore::GetInstance().GetDevice().createCommandPool(
			vk::CommandPoolCreateInfo()
			.setQueueFamilyIndex(m_QueueFamilyIndices.ComputeFamily)
			.setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer)
		);
		if (!result)
			Log<LogLevel::Critical>("Failed to create dynamic compute command pool: {}", vk::to_string(result.error()));
		VulkanCore::SetDynamicComputeCommandPool(std::move(result).value());
		Log<LogLevel::Trace>("Created reusable compute command pool with handle {}", static_cast<void*>(*vkCore.GetDynamicComputeCommandPool()));

		VulkanCore::SetupTransferPools();
		VulkanCore::SetupSemaphores();
	}

	void VulkanContext::WriteCommandBuffers()
	{
		auto& vkCore = VulkanCore::GetInstance();
		m_BeginRenderCmdBuf = vkCore.GetGraphicsCommandBuffer();
		m_EndRenderCmdBuf = vkCore.GetGraphicsCommandBuffer();

		constexpr vk::ClearValue clearColour(vk::ClearColorValue(std::array<f32, 4>{0.0, 0.0, 0.0, 1.0}));

		const vk::Rect2D rect(
			vk::Offset2D(0, 0),
			vk::Extent2D(m_WindowProperties.PixelWidth, m_WindowProperties.PixelHeight)
		);

		for (uSize i = 0; i != vkCore.GetSwapchainImageViews().size(); i++)
		{
			Log<LogLevel::Debug>("PixelSize at record time: {}x{}",
					m_WindowProperties.PixelWidth,
					m_WindowProperties.PixelHeight
				);
			const auto& cmdBuf = m_BeginRenderCmdBuf[i];

			std::array imageMemoryBarrier = { vk::ImageMemoryBarrier2()
					.setSrcStageMask(vk::PipelineStageFlagBits2::eNone)
					.setDstStageMask(vk::PipelineStageFlagBits2::eColorAttachmentOutput)
					.setSrcAccessMask(vk::AccessFlagBits2::eNone)
					.setDstAccessMask(vk::AccessFlagBits2::eColorAttachmentWrite)
					.setOldLayout(vk::ImageLayout::eUndefined)
					.setNewLayout(vk::ImageLayout::eColorAttachmentOptimal)
					.setImage(vkCore.GetSwapchainImages()[i])
					.setSubresourceRange(vk::ImageSubresourceRange()
						.setAspectMask(vk::ImageAspectFlagBits::eColor)
						.setBaseMipLevel(0)
						.setLevelCount(1)
						.setBaseArrayLayer(0)
						.setLayerCount(1)
					) };

			if (const auto cmdBeginResult = cmdBuf.begin(vk::CommandBufferBeginInfo()); !cmdBeginResult)
				Log<LogLevel::Critical>("Failed to begin command buffer. Error: {}", vk::to_string(cmdBeginResult.error()));

			cmdBuf.pipelineBarrier2(vk::DependencyInfo()
				.setImageMemoryBarriers(imageMemoryBarrier)
			);

			const std::array renderingAttachmentInfo = {
				vk::RenderingAttachmentInfo()
					.setImageView(vkCore.GetSwapchainImageViews()[i])
					.setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
					.setLoadOp(vk::AttachmentLoadOp::eClear)
					.setStoreOp(vk::AttachmentStoreOp::eStore)
					.setClearValue(clearColour)
			};

			cmdBuf.beginRendering(vk::RenderingInfo()
				.setRenderArea(rect)
				.setLayerCount(1)
				.setColorAttachmentCount(1)
				.setColorAttachments(renderingAttachmentInfo)
			);

			cmdBuf.setViewport(0, vk::Viewport(0.0f, 0.0f, static_cast<f32>(m_WindowProperties.PixelWidth), static_cast<f32>(m_WindowProperties.PixelHeight)));
			cmdBuf.setScissor(0, rect);
			cmdBuf.endRendering();

			if (const auto cmdEndResult = cmdBuf.end(); !cmdEndResult)
				Log<LogLevel::Critical>("Failed to end command buffer. Error: {}", vk::to_string(cmdEndResult.error()));
		}

		for (uSize i = 0; i != vkCore.GetSwapchainImageViews().size(); i++)
		{
			const auto& cmdBuf = m_EndRenderCmdBuf[i];
			if (const auto cmdBeginResult = cmdBuf.begin(vk::CommandBufferBeginInfo()); !cmdBeginResult)
				Log<LogLevel::Critical>("Failed to begin command buffer. Error: {}", vk::to_string(cmdBeginResult.error()));

			const std::array imageMemoryBarrier = {
				vk::ImageMemoryBarrier2()
					.setSrcStageMask(vk::PipelineStageFlagBits2::eColorAttachmentOutput)
					.setDstStageMask(vk::PipelineStageFlagBits2::eNone)
					.setSrcAccessMask(vk::AccessFlagBits2::eColorAttachmentWrite)
					.setDstAccessMask(vk::AccessFlagBits2::eNone)
					.setOldLayout(vk::ImageLayout::eColorAttachmentOptimal)
					.setNewLayout(vk::ImageLayout::ePresentSrcKHR)
					.setImage(vkCore.GetSwapchainImages()[i])
					.setSubresourceRange(vk::ImageSubresourceRange()
						.setAspectMask(vk::ImageAspectFlagBits::eColor)
						.setBaseMipLevel(0)
						.setLevelCount(1)
						.setBaseArrayLayer(0)
						.setLayerCount(1)
					)
			};

			cmdBuf.pipelineBarrier2(vk::DependencyInfo()
				.setImageMemoryBarriers(imageMemoryBarrier)
			);
			if (const auto cmdEndResult = cmdBuf.end(); !cmdEndResult)
				Log<LogLevel::Critical>("Failed to end command buffer. Error: {}", vk::to_string(cmdEndResult.error()));
		}
	}

	void VulkanContext::CreateVulkanMemoryAllocator()
	{
		auto& vkCore = VulkanCore::GetInstance();

		constexpr vma::AllocatorCreateFlags allocatorFlags = vma::AllocatorCreateFlagBits::eKhrMaintenance5 |
			vma::AllocatorCreateFlagBits::eKhrDedicatedAllocation |
			vma::AllocatorCreateFlagBits::eKhrBindMemory2 |
			vma::AllocatorCreateFlagBits::eExtMemoryPriority |
			vma::AllocatorCreateFlagBits::eExtMemoryBudget |
			vma::AllocatorCreateFlagBits::eBufferDeviceAddress;

		const auto allocatorCreateInfo = vma::AllocatorCreateInfo()
			.setPhysicalDevice(vkCore.GetPhysicalDev())
			.setVulkanApiVersion(g_VulkanVersion)
			.setFlags(allocatorFlags)
			.setPreferredLargeHeapBlockSize(256ull * 1024 * 1024); // 256mb

		auto allocator = vma::raii::createAllocator(vkCore.GetVKInstance(), vkCore.GetDevice(), allocatorCreateInfo);
		if (!allocator)
			Log<LogLevel::Critical>("Failed to create Vulkan memory allocator. Error: {}", vk::to_string(allocator.error()));

		VulkanCore::SetVulkanMemoryAllocator(std::move(allocator).value());
	}

	void VulkanContext::RecreateVulkanSwapchain()
	{
		WaitForIdle();
		VulkanCore::DestroySemaphores();
		VulkanCore::ClearSwapchainImagesAndViews();
		CreateSwapchain();
		VulkanCore::SetupSemaphores();
	}

	void VulkanContext::RewriteCommandBuffers()
	{
		WaitForIdle();

		m_BeginRenderCmdBuf.clear();
		m_EndRenderCmdBuf.clear();

		WriteCommandBuffers();
	}

	void VulkanContext::Minimize()
	{
		WaitForIdle();
		VulkanCore::ClearSwapchainImagesAndViews();
		m_IsMinimized = true;
	}

	void VulkanContext::Restore()
	{
		if (!m_IsMinimized)
			return;

		m_IsMinimized = false;
		CreateSwapchain();
		RewriteCommandBuffers();
	}
}
