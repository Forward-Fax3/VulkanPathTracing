#pragma once
#include "Core.hpp"
#include <string_view>
#include <vector>
#include <span>

#include <OpenImageIO/imageio.h>

#include <glm/glm.hpp>


namespace OWC
{
	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	class ImageLoader
	{
	public:
		ImageLoader() = default;
		explicit ImageLoader(std::nullptr_t) {}
		explicit ImageLoader(std::string path);
		explicit ImageLoader(std::span<const std::byte> data);
		virtual ~ImageLoader() = default;

		ImageLoader& operator=(std::nullptr_t) { m_ImageData.clear(); m_Width = 0; m_Height = 0; return *this; }

		ImageLoader(const ImageLoader&) = delete;
		ImageLoader& operator=(const ImageLoader&) = delete;
		ImageLoader(ImageLoader&&) = default;
		ImageLoader& operator=(ImageLoader&&) = default;

		[[nodiscard]] const std::vector<glm::vec<elementSize, Type, Qualifier>>& GetImageData() const { return m_ImageData; }
		[[nodiscard]] const glm::vec<elementSize, Type, Qualifier>& GetPixel(const uSize x, const uSize y) const { return m_ImageData[y * m_Width + x]; }
		// expects x and y to be in the range [0.0, 1.0]
		[[nodiscard]] const glm::vec<elementSize, Type, Qualifier>& GetPixel(const f32 x, const f32 y) const { return m_ImageData[static_cast<uSize>(y * static_cast<f32>(m_Height)) * m_Width + static_cast<uSize>(x * static_cast<f32>(m_Width))]; }
		[[nodiscard]] uSize GetWidth() const { return m_Width; }
		[[nodiscard]] uSize GetHeight() const { return m_Height; }

		// static loaders for loading straight into a given memory buffer
		static Vec2u32 LoadIntoBuffer(std::string path, std::span<std::byte> buffer, i32 startChannel = 0, i32 endChannel = -1, i32 strideSizeInBytes = -1);
		static Vec2u32 LoadIntoBuffer(std::span<const std::byte> data, std::span<std::byte> buffer, i32 startChannel = 0, i32 endChannel = -1, i32 strideSizeInBytes = -1);

	private:
		static OIIO::ImageInput::unique_ptr OpenImage(const std::string& path);
		static Vec2u32 ReadIntoBuffer(OIIO::ImageInput& image, std::span<std::byte> buffer, i32 startChannel, i32 endChannel, i32 strideSizeInBytes);

		[[nodiscard]] static consteval OIIO::TypeDesc GetOIIOTypeDesc()
		{
			return OIIO::TypeDescFromC_v<Type>;
		}

	private:
		using GLMVector = glm::vec<elementSize, Type, Qualifier>;
		std::vector<GLMVector> m_ImageData;
		uSize m_Width = 0;
		uSize m_Height = 0;
	};
}

#include "ImageLoader.inl"
