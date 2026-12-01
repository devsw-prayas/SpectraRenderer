#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#include <StlMemOps.h>

#define STL_TEST_CHECK(expr) \
	do { \
		if (!(expr)) { \
			std::fprintf(stderr, "CHECK FAILED %s:%d: %s\n", __FILE__, __LINE__, #expr); \
			std::abort(); \
		} \
	} while (false)

class GuardedBuffer final {
private:
	uint8_t* m_rawAlloc{ nullptr };
	size_t m_payloadCapacity{ 0 };
	static constexpr size_t kCanarySize = 64;
	static constexpr uint8_t kCanaryByte = 0xCD;

public:
	GuardedBuffer() noexcept = default;

	~GuardedBuffer() noexcept {
		freeBuffer();
	}

	GuardedBuffer(const GuardedBuffer&) = delete;
	GuardedBuffer& operator=(const GuardedBuffer&) = delete;
	GuardedBuffer(GuardedBuffer&&) = delete;
	GuardedBuffer& operator=(GuardedBuffer&&) = delete;

	void allocate(size_t v_Size) noexcept {
		freeBuffer();
		m_payloadCapacity = v_Size;
		const size_t totalBytes = v_Size + 2 * kCanarySize;
		m_rawAlloc = static_cast<uint8_t*>(_aligned_malloc(totalBytes, 64));
		STL_TEST_CHECK(m_rawAlloc != nullptr);
		resetCanaries();
	}

	void freeBuffer() noexcept {
		if (m_rawAlloc != nullptr) {
			_aligned_free(m_rawAlloc);
			m_rawAlloc = nullptr;
		}
		m_payloadCapacity = 0;
	}

	void resetCanaries() noexcept {
		if (m_rawAlloc == nullptr) {
			return;
		}
		std::memset(m_rawAlloc, kCanaryByte, kCanarySize);
		std::memset(m_rawAlloc + kCanarySize + m_payloadCapacity, kCanaryByte, kCanarySize);
	}

	uint8_t* data(size_t v_Offset = 0) noexcept {
		STL_TEST_CHECK(m_rawAlloc != nullptr);
		STL_TEST_CHECK(v_Offset <= m_payloadCapacity);
		return m_rawAlloc + kCanarySize + v_Offset;
	}

	const uint8_t* data(size_t v_Offset = 0) const noexcept {
		STL_TEST_CHECK(m_rawAlloc != nullptr);
		STL_TEST_CHECK(v_Offset <= m_payloadCapacity);
		return m_rawAlloc + kCanarySize + v_Offset;
	}

	bool canariesIntact() const noexcept {
		if (m_rawAlloc == nullptr) {
			return true;
		}
		for (size_t i = 0; i < kCanarySize; ++i) {
			if (m_rawAlloc[i] != kCanaryByte) {
				return false;
			}
		}
		const uint8_t* postCanary = m_rawAlloc + kCanarySize + m_payloadCapacity;
		for (size_t i = 0; i < kCanarySize; ++i) {
			if (postCanary[i] != kCanaryByte) {
				return false;
			}
		}
		return true;
	}

	static void fillDeterministic(void* p_Dst, size_t v_Size, uint32_t v_Seed = 1) noexcept {
		auto* dst = static_cast<uint8_t*>(p_Dst);
		for (size_t i = 0; i < v_Size; ++i) {
			dst[i] = static_cast<uint8_t>((i * 131 + v_Seed) & 0xFF);
		}
	}
};

// Moves v_Size bytes from offset v_Base to v_Base + v_Delta inside a scratch window, once through
// Stl::Memory::memMove and once through std::memmove, then compares the whole window including the
// margins on both sides. The window is filled with xorshift noise so no shift distance can line up
// with a repeating pattern and hide a wrong copy.
class MoveChecker final {
private:
	GuardedBuffer m_pristine;
	GuardedBuffer m_got;
	GuardedBuffer m_ref;
	size_t m_capacity{ 0 };

public:
	static constexpr size_t kMargin = 64;
	static constexpr size_t kMaxBase = 63;

	static constexpr size_t windowFor(size_t v_Size, size_t v_Distance) noexcept {
		return v_Size + v_Distance + 2 * kMargin + kMaxBase;
	}

	void allocate(size_t v_Capacity) noexcept {
		m_capacity = v_Capacity;
		m_pristine.allocate(v_Capacity);
		m_got.allocate(v_Capacity);
		m_ref.allocate(v_Capacity);
		uint64_t state = 0x9E3779B97F4A7C15ull;
		uint8_t* bytes = m_pristine.data(0);
		for (size_t i = 0; i < v_Capacity; ++i) {
			state ^= state << 13;
			state ^= state >> 7;
			state ^= state << 17;
			bytes[i] = static_cast<uint8_t>(state >> 32);
		}
	}

	void freeBuffers() noexcept {
		m_pristine.freeBuffer();
		m_got.freeBuffer();
		m_ref.freeBuffer();
		m_capacity = 0;
	}

	void check(size_t v_Size, long long v_Delta, size_t v_Base) noexcept {
		const size_t distance = v_Delta < 0 ? static_cast<size_t>(-v_Delta) : static_cast<size_t>(v_Delta);
		const size_t window = windowFor(v_Size, distance);
		STL_TEST_CHECK(v_Base <= kMaxBase);
		STL_TEST_CHECK(window <= m_capacity);

		std::memcpy(m_got.data(0), m_pristine.data(0), window);
		std::memcpy(m_ref.data(0), m_pristine.data(0), window);
		m_got.resetCanaries();

		const size_t low = kMargin + v_Base;
		const size_t srcOffset = v_Delta >= 0 ? low : low + distance;
		const size_t dstOffset = v_Delta >= 0 ? low + distance : low;
		Stl::Memory::memMove(m_got.data(dstOffset), m_got.data(srcOffset), v_Size);
		std::memmove(m_ref.data(dstOffset), m_ref.data(srcOffset), v_Size);

		STL_TEST_CHECK(m_got.canariesIntact());
		if (std::memcmp(m_got.data(0), m_ref.data(0), window) != 0) {
			std::fprintf(stderr, "memMove mismatch: size=%zu delta=%lld base=%zu\n", v_Size, v_Delta, v_Base);
			std::abort();
		}
	}
};
