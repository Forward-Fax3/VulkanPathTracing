#pragma once
#include "Core.hpp"
#include "ImageLoader.hpp"
#include "Log.hpp"

#include <OpenImageIO/imageio.h>
#include <OpenImageIO/filesystem.h>

#include <algorithm>
#include <filesystem>
#include <memory>


namespace OWC
{
	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	ImageLoader<Type, elementSize, Qualifier>::ImageLoader(std::string path)
	{
		const auto imageDataOIIO = OpenImage(path);
		if (!imageDataOIIO)
			return;

		const auto& specs = imageDataOIIO->spec();

		m_Width = static_cast<uSize>(specs.width);
		m_Height = static_cast<uSize>(specs.height);

		m_ImageData.resize(m_Width * m_Height);
		if (!imageDataOIIO->read_image(0, 0, 0, elementSize, GetOIIOTypeDesc(), m_ImageData.data(), sizeof(GLMVector)))
			Log<LogLevel::Error>("Failed to copy image from data. Error: {}", OIIO::geterror());
	}

	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	ImageLoader<Type, elementSize, Qualifier>::ImageLoader(const std::span<const std::byte> data)
	{
		OIIO::Filesystem::IOMemReader memReader{ data.data(), data.size_bytes() };
		const auto imageDataOIIO = OIIO::ImageInput::open(".", nullptr, &memReader);

		if (!imageDataOIIO)
		{
			Log<LogLevel::Error>("Failed to load image from data. Error: {}", OIIO::geterror());
			return;
		}

		const auto& spec = imageDataOIIO->spec();
		m_Width = static_cast<uSize>(spec.width);
		m_Height = static_cast<uSize>(spec.height);

		m_ImageData.resize(m_Width * m_Height);
		if (!imageDataOIIO->read_image(0, 0, 0, elementSize, GetOIIOTypeDesc(), m_ImageData.data(), sizeof(GLMVector)))
			Log<LogLevel::Error>("Failed to copy image from data. Error: {}", OIIO::geterror());
	}

	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	Vec2u32 ImageLoader<Type, elementSize, Qualifier>::LoadIntoBuffer(std::string path, const std::span<std::byte> buffer, const i32 startChannel, const i32 endChannel, const i32 strideSizeInBytes)
	{
		const auto imageDataOIIO = OpenImage(path);
		return imageDataOIIO ? ReadIntoBuffer(*imageDataOIIO, buffer, startChannel, endChannel, strideSizeInBytes) : Vec2u32{ 0 };
	}

	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	Vec2u32 ImageLoader<Type, elementSize, Qualifier>::LoadIntoBuffer(const std::span<const std::byte> data, const std::span<std::byte> buffer, const i32 startChannel, const i32 endChannel, const i32 strideSizeInBytes)
	{
		OIIO::Filesystem::IOMemReader memReader{ data.data(), data.size_bytes() };
		const auto imageDataOIIO = OIIO::ImageInput::open(".", nullptr, &memReader);
		if (!imageDataOIIO)
		{
			Log<LogLevel::Error>("Failed to load image from data. Error: {}", OIIO::geterror());
			return Vec2u32{ 0 };
		}

		return ReadIntoBuffer(*imageDataOIIO, buffer, startChannel, endChannel, strideSizeInBytes);
	}

	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	OIIO::ImageInput::unique_ptr ImageLoader<Type, elementSize, Qualifier>::OpenImage(const std::string& path)
	{
		namespace fs = std::filesystem;
		std::u8string normalized(path.begin(), path.end());
		std::ranges::replace(normalized, u8'\\', u8'/');
		const fs::path imagePath{ normalized };
		std::error_code ec;
		fs::path dir;
		if (!imagePath.is_absolute())
		{
			dir = fs::current_path(ec);
			if (ec)
			{
				Log<LogLevel::Error>("OpenImage: current_path failed: {}", ec.message());
				return nullptr;
			}
		}

		std::string error;
		while (true)
		{
			if (const auto candidate = dir / imagePath;
				fs::is_regular_file(candidate, ec))
			{
				const auto filename = candidate.generic_u8string();
				if (auto image = OIIO::ImageInput::open(std::string(filename.begin(), filename.end())))
					return image;
				error = OIIO::geterror();
			}
			else if (ec && ec != std::errc::no_such_file_or_directory && ec != std::errc::not_a_directory)
				error = ec.message();

			auto parent = dir.parent_path();
			if (parent == dir)
				break;
			dir = std::move(parent);
		}

		Log<LogLevel::Error>("Failed to load image from path: {}. Error: {}", path, error.empty() ? "No regular file found" : error);
		return nullptr;
	}

	template <typename Type, uSize elementSize, glm::qualifier Qualifier>
	Vec2u32 ImageLoader<Type, elementSize, Qualifier>::ReadIntoBuffer(OIIO::ImageInput& image, std::span<std::byte> buffer, const i32 startChannel, const i32 endChannel, const i32 strideSizeInBytes)
	{
		if (strideSizeInBytes < -1)
		{
			Log<LogLevel::Error>("Invalid stride size ({}) in bytes given to ImageLoader<{}, {}, {}>::ReadIntoBuffer",
				strideSizeInBytes,
				typeid(Type).name(),
				elementSize,
				static_cast<int>(Qualifier));
			return Vec2u32{ 0 };
		}

		const auto& spec = image.spec();
		const auto width = static_cast<u32>(spec.width);
		const auto height = static_cast<u32>(spec.height);

		const i32 channelEnd = endChannel == -1 ? spec.nchannels : endChannel;

		if (startChannel < 0 || startChannel >= channelEnd || channelEnd > spec.nchannels)
		{
			Log<LogLevel::Error>("Invalid channel range [{}, {})", startChannel, channelEnd);
			return Vec2u32{ 0 };
		}

		const OIIO::stride_t xStride = strideSizeInBytes == -1 ? static_cast<OIIO::stride_t>(sizeof(GLMVector)) : strideSizeInBytes;

		if (const uSize pixelSize = sizeof(Type) * (channelEnd - startChannel);
			xStride <= 0 || static_cast<uSize>(xStride) < pixelSize)
		{
			Log<LogLevel::Error>("Invalid pixel stride of {} bytes", xStride);
			return Vec2u32{ 0 };
		}

		if (buffer.size_bytes() < static_cast<uSize>(xStride * width * height))
		{
			Log<LogLevel::Error>("Buffer too small for a {} x {} image", width, height);
			return Vec2u32{ 0 };
		}

		if (!image.read_image(0, 0, startChannel, channelEnd,
			GetOIIOTypeDesc(), buffer.data(), xStride))
		{
			Log<LogLevel::Error>("Failed to copy image into buffer. Error: {}", image.geterror());
			return Vec2u32{ 0 };
		}

		return Vec2u32{ width, height };
	}
}
