#pragma once
#include "ImageLoader.hpp"

#include <cstddef>
#include <span>
#include <memory>
#include <vector>
#include <map>
#include <glm/vec4.hpp>

#include "RendererCore.hpp"

#include "tiny_gltf_v3.h"


namespace OWC::Graphics
{
	class VertexBuffer
	{
	public:
		VertexBuffer() = default;
		virtual ~VertexBuffer() = default;
		VertexBuffer(VertexBuffer&) = delete;
		VertexBuffer& operator=(const VertexBuffer&) = delete;
		VertexBuffer(VertexBuffer&&) noexcept = default;
		VertexBuffer& operator=(VertexBuffer&&) noexcept = default;

		virtual void Resize(uSize size) = 0;
		OWC_FORCE_INLINE void Update(const std::span<const std::byte> data, const uSize offset = 0)
		{
			ImplUpdate(data, offset);
		}

		[[nodiscard]] virtual uSize GetNumOfVertices() const = 0;
		[[nodiscard]] virtual uSize GetVertexSize() const = 0;

		// must use resize before use
		static std::shared_ptr<VertexBuffer> CreateVertexBuffer(uSize vertexSize);
		static std::shared_ptr<VertexBuffer> CreateVertexBuffer(uSize size, uSize vertexSize);

	private:
		virtual void ImplUpdate(std::span<const std::byte> data, uSize offset) = 0;
	};

	class IndexBuffer
	{
	public:
		IndexBuffer() = default;
		virtual ~IndexBuffer() = default;
		IndexBuffer(IndexBuffer&) = delete;
		IndexBuffer& operator=(const IndexBuffer&) = delete;
		IndexBuffer(IndexBuffer&&) noexcept = default;
		IndexBuffer& operator=(IndexBuffer&&) noexcept = default;

		virtual void Resize(uSize size) = 0;
		OWC_FORCE_INLINE void Update(const std::span<const std::byte> data, const uSize offset = 0)
		{
			ImplUpdate(data, offset);
		}

		[[nodiscard]] virtual uSize GetNumberOfIndices() const = 0;

		static std::shared_ptr<IndexBuffer> CreateIndexBuffer();
		static std::shared_ptr<IndexBuffer> CreateIndexBuffer(uSize numOfIndices);

	private:
		virtual void ImplUpdate(std::span<const std::byte> data, uSize offset) = 0;
	};

	class UniformBuffer
	{
	public:
		UniformBuffer() = default;
		virtual ~UniformBuffer() = default;
		UniformBuffer(UniformBuffer&) = default;
		UniformBuffer& operator=(const UniformBuffer&) = default;
		UniformBuffer(UniformBuffer&&) noexcept = default;
		UniformBuffer& operator=(UniformBuffer&&) noexcept = default;

		OWC_FORCE_INLINE void UpdateBufferData(const std::span<const std::byte> data, const uSize size = 0, const uSize offset = 0)
		{
			UpdateBufferDataImpl(data, size, offset);
		}

		static std::shared_ptr<UniformBuffer> CreateUniformBuffer(uSize size);

	private:
		virtual void UpdateBufferDataImpl(std::span<const std::byte> data, uSize size, uSize offset) = 0;
	};

	class TextureImage
	{
	public:
		TextureImage() = default;
		virtual ~TextureImage() = default;
		TextureImage(TextureImage&) = default;
		TextureImage& operator=(const TextureImage&) = default;
		TextureImage(TextureImage&&) noexcept = default;
		TextureImage& operator=(TextureImage&&) noexcept = default;

		virtual void UpdateBufferData(const std::vector<Vec4>& data) = 0;
		virtual void UpdateBufferData(const std::span<const std::byte>& data) = 0;

		static std::shared_ptr<TextureImage> CreateStorageImage(const ImageLoader<f32, 4, glm::aligned_highp>& image);
		static std::shared_ptr<TextureImage> CreateStorageImage(u32 width, u32 height, Format format, AccessMask accessMask = AccessMask::None, StageMask stageMask = StageMask::TopOfPipe, ImageLayout imageLayout = ImageLayout::General);
	};

	class DynamicTextureBuffer // a texture that can be updated every frame
	{
	public:
		DynamicTextureBuffer() = default;
		virtual ~DynamicTextureBuffer() = default;
		DynamicTextureBuffer(DynamicTextureBuffer&) = default;
		DynamicTextureBuffer& operator=(const DynamicTextureBuffer&) = default;
		DynamicTextureBuffer(DynamicTextureBuffer&&) noexcept = default;
		DynamicTextureBuffer& operator=(DynamicTextureBuffer&&) noexcept = default;
		virtual void UpdateBufferData(const std::vector<Vec4>& data) = 0;

		static std::shared_ptr<DynamicTextureBuffer> CreateDynamicTextureBuffer(u32 width, u32 height, Format format, AccessMask accessMask, StageMask stageMask, ImageLayout imageLayout);
	};

	class GeneralBuffer
	{
	public:
		virtual ~GeneralBuffer() = default;

		template <typename T>
		requires std::is_trivially_copyable_v<T>
		OWC_FORCE_INLINE void UpdateBufferData(const T* const data, const uSize count = 0, const uSize offset = 0)
		{
			UpdateBufferData(std::as_bytes(std::span{ data, count }), offset);
		}

		template <std::ranges::contiguous_range R>
		requires std::is_trivially_copyable_v<std::ranges::range_value_t<R>>
		OWC_FORCE_INLINE void UpdateBufferData(const R& data, const uSize offset = 0)
		{
			UpdateBufferDataImpl(std::as_bytes(std::span{ data }), offset);
		}

		[[nodiscard]] virtual u64 GetDeviceBufferPtr() const = 0;
		[[nodiscard]] virtual uSize GetSize() const = 0;

		static std::shared_ptr<GeneralBuffer> CreateGeneralBuffer(uSize size, uSize alignment = 0);

	protected:
		GeneralBuffer() = default;
		GeneralBuffer(const GeneralBuffer&) = default;
		GeneralBuffer& operator=(const GeneralBuffer&) = default;
		GeneralBuffer(GeneralBuffer&&) noexcept = default;
		GeneralBuffer& operator=(GeneralBuffer&&) noexcept = default;

	private:
		virtual void UpdateBufferDataImpl(std::span<const std::byte> data, uSize offset) = 0;
	};

	class HostVisibleUniformBuffer
	{
	public:
		virtual ~HostVisibleUniformBuffer() = default;
		HostVisibleUniformBuffer(HostVisibleUniformBuffer&) = default;
		HostVisibleUniformBuffer& operator=(const HostVisibleUniformBuffer&) = default;
		HostVisibleUniformBuffer(HostVisibleUniformBuffer&&) noexcept = default;
		HostVisibleUniformBuffer& operator=(HostVisibleUniformBuffer&&) noexcept = default;

		/* offset is in bytes */
		template<typename T>
		void UpdateBufferData(const T* data, const uSize count, const uSize offset = 0) { UpdateBufferDataImpl(std::as_bytes(std::span(data, count)), offset); }
		void UpdateBufferData(const std::span<const std::byte> data, const uSize offset = 0) { UpdateBufferDataImpl(data, offset); }

		static std::shared_ptr<HostVisibleUniformBuffer> CreateHostVisibleBuffer(uSize size, uSize alignment = 0);

	protected:
		HostVisibleUniformBuffer() = default;

	private:
		virtual void UpdateBufferDataImpl(std::span<const std::byte> data, uSize offset) = 0;
	};

	class TextureArraySampler
	{
	public:
		TextureArraySampler() = default;
		virtual ~TextureArraySampler() = default;
		TextureArraySampler(TextureArraySampler&) = default;
		TextureArraySampler& operator=(const TextureArraySampler&) = default;
		TextureArraySampler(TextureArraySampler&&) noexcept = default;
		TextureArraySampler& operator=(TextureArraySampler&&) noexcept = default;

		static std::shared_ptr<TextureArraySampler> CreateEmptyTextureArraySampler();
		static std::shared_ptr<TextureArraySampler> CreateTextureArraySampler(const tg3_sampler& sampler);
	};

	class TextureArray
	{
	public:
		TextureArray() = default;
		virtual ~TextureArray() = default;
		TextureArray(TextureArray&) = default;
		TextureArray& operator=(const TextureArray&) = default;
		TextureArray(TextureArray&&) noexcept = default;
		TextureArray& operator=(TextureArray&&) noexcept = default;

		static std::shared_ptr<TextureArray> CreateEmptyTextureArray();
		static std::shared_ptr<TextureArray> CreateColourTextureArray(const tg3_model& model, const std::vector<u32>& indexing, std::string_view pathToGltf);
		static std::shared_ptr<TextureArray> CreateNormalTextureArray(const tg3_model& model, const std::vector<u32>& indexing, std::string_view pathToGltf);
		static std::shared_ptr<TextureArray> CreateMetallicRoughnessTextureArray(const tg3_model& model, const std::vector<u32>& indexing, std::string_view pathToGltf);
		static std::shared_ptr<TextureArray> CreateEmissiveTextureArray(const tg3_model& model, const std::vector<u32>& indexing, std::string_view pathToGltf);
	};
}
