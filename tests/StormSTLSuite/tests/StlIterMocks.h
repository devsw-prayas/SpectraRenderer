#pragma once
#include <cstddef>
#include <cstdint>

#include <StlIterable.h>

// Dummy containers for the iterator infrastructure tests. They carry only the members the
// layout checks look at; there are no real StormSTL containers yet.
namespace StlIterMocks {
	// Contiguous layout through the pointer + size members, private, with the required friend.
	template<typename T>
	class MockVec final {
		friend struct Stl::Iterable::IterAccess;

	private:
		T* m_Data{ nullptr };
		size_t m_Size{ 0 };

	public:
		MockVec(T* p_Data, size_t v_Size) noexcept : m_Data(p_Data), m_Size(v_Size) {}
	};

	// Contiguous layout through a C array member (the StaticArray shape: no m_Size).
	template<typename T, size_t N>
	class MockArr final {
		friend struct Stl::Iterable::IterAccess;

	private:
		T m_Data[N]{};

	public:
		T& at(size_t v_Index) noexcept { return m_Data[v_Index]; }
	};

	// m_Size of a narrower integer type: still has to count as contiguous.
	class MockNarrowSize final {
		friend struct Stl::Iterable::IterAccess;

	private:
		int* m_Data{ nullptr };
		uint32_t m_Size{ 0 };

	public:
		MockNarrowSize(int* p_Data, uint32_t v_Size) noexcept : m_Data(p_Data), m_Size(v_Size) {}
	};

	// The right member names, but IterAccess is not a friend: must be rejected.
	class MockNoFriend final {
	private:
		int* m_Data{ nullptr };
		size_t m_Size{ 0 };

	public:
		size_t touch() const noexcept { return m_Size + (m_Data != nullptr); }
	};

	// Befriended, but with other member names: must be rejected.
	class MockWrongNames final {
		friend struct Stl::Iterable::IterAccess;

	private:
		int* m_Ptr{ nullptr };
		size_t m_Count{ 0 };

	public:
		size_t touch() const noexcept { return m_Count + (m_Ptr != nullptr); }
	};

	// Befriended, m_Data present, but m_Size is not a count: must be rejected.
	struct NotACount final {};
	class MockBadSize final {
		friend struct Stl::Iterable::IterAccess;

	private:
		int* m_Data{ nullptr };
		NotACount m_Size{};

	public:
		bool touch() const noexcept { return m_Data != nullptr; }
	};

	// No storage members at all: must be rejected without a hard error.
	struct MockEmpty final {};

	// Mock iterators. MockIter takes one parameter; MockDirIter has a defaulted second one,
	// the shape planned for ContiguousIter<D, IterDir = Forward>, and MockRevIter is its alias.
	template<typename D>
	struct MockIter final {
		D* m_Ds;
		explicit MockIter(D& r_Ds) noexcept : m_Ds(&r_Ds) {}
	};

	template<typename D, int K = 0>
	struct MockDirIter final {
		D* m_Ds;
		explicit MockDirIter(D& r_Ds) noexcept : m_Ds(&r_Ds) {}
	};

	template<typename D>
	using MockRevIter = MockDirIter<D, 1>;

	// Listed nowhere: Iterate::on must refuse it (compile-time only, see TestFixture33).
	template<typename D>
	struct MockStrayIter final {
		D* m_Ds;
		explicit MockStrayIter(D& r_Ds) noexcept : m_Ds(&r_Ds) {}
	};
}

template<>
struct Stl::Iterable::IterIntrospect<StlIterMocks::MockVec<int>> final {
	using Tags = TagTup<StlIterMocks::MockIter<StlIterMocks::MockVec<int>>,
	                    StlIterMocks::MockDirIter<StlIterMocks::MockVec<int>>,
	                    StlIterMocks::MockRevIter<StlIterMocks::MockVec<int>>,
	                    ContiguousIter<StlIterMocks::MockVec<int>>,
	                    ReverseContiguousIter<StlIterMocks::MockVec<int>>>;
};

template<>
struct Stl::Iterable::IterIntrospect<StlIterMocks::MockArr<int, 8>> final {
	using Tags = TagTup<StlIterMocks::MockIter<StlIterMocks::MockArr<int, 8>>,
	                    ContiguousIter<StlIterMocks::MockArr<int, 8>>,
	                    ReverseContiguousIter<StlIterMocks::MockArr<int, 8>>>;
};

// Forward only: on<ReverseContiguousIter> must be refused for this one.
template<>
struct Stl::Iterable::IterIntrospect<StlIterMocks::MockVec<double>> final {
	using Tags = TagTup<ContiguousIter<StlIterMocks::MockVec<double>>>;
};
