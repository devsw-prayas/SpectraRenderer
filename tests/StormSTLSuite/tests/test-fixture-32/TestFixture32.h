#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <type_traits>

#include "../StlIterMocks.h"
#include "../StlTestSupport.h"

namespace TestFixture32Checks {
	using namespace Stl::Iterable;
	using namespace StlIterMocks;

	// TagTup membership.
	static_assert(IsTagType<int, TagTup<float, int>>);
	static_assert(!IsTagType<int, TagTup<float, double>>);
	static_assert(!IsTagType<int, TagTup<>>);
	static_assert(!IsTagType<int, int>, "a non-TagTup list is never a match");
	static_assert(!IsTagType<const int, TagTup<int>>, "membership is exact, cv included");

	// The primary IterIntrospect means "not iterable".
	static_assert(std::is_same_v<IterIntrospect<MockEmpty>::Tags, TagTup<>>);
	static_assert(std::is_same_v<IterIntrospect<MockNoFriend>::Tags, TagTup<>>);

	// Contiguous layout detection.
	static_assert(ContiguousLayout<MockVec<int>>);
	static_assert(ContiguousLayout<const MockVec<int>>);
	static_assert(ContiguousLayout<MockVec<double>>);
	static_assert(ContiguousLayout<MockArr<int, 8>>);
	static_assert(ContiguousLayout<const MockArr<int, 8>>);
	static_assert(ContiguousLayout<MockNarrowSize>);
	static_assert(!ContiguousLayout<MockNoFriend>, "private members without the friend must not be seen");
	static_assert(!ContiguousLayout<MockWrongNames>);
	static_assert(!ContiguousLayout<MockBadSize>);
	static_assert(!ContiguousLayout<MockEmpty>);
	static_assert(!ContiguousLayout<int>);

	// data() keeps the container's constness.
	static_assert(std::is_same_v<decltype(IterAccess::data(std::declval<MockVec<int>&>())), int*>);
	static_assert(std::is_same_v<decltype(IterAccess::data(std::declval<const MockVec<int>&>())), const int*>);
	static_assert(std::is_same_v<decltype(IterAccess::data(std::declval<MockArr<int, 8>&>())), int*>);
	static_assert(std::is_same_v<decltype(IterAccess::data(std::declval<const MockArr<int, 8>&>())), const int*>);
	static_assert(std::is_same_v<decltype(IterAccess::size(std::declval<MockNarrowSize&>())), size_t>);
}

class TestFixture32 final
	: public Hades::Runtime::IFixture<TestFixture32, Hades::Runtime::NullDeviceAdapter> {
private:
	int m_storage[5]{ 10, 20, 30, 40, 50 };

public:
	explicit TestFixture32(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using Stl::Iterable::IterAccess;
		using namespace StlIterMocks;

		// Pointer + size layout: data() and size() return the stored values.
		MockVec<int> l_vec(m_storage, 5);
		STL_TEST_CHECK(IterAccess::data(l_vec) == m_storage);
		STL_TEST_CHECK(IterAccess::size(l_vec) == 5);

		const MockVec<int>& l_constVec = l_vec;
		STL_TEST_CHECK(IterAccess::data(l_constVec) == m_storage);
		STL_TEST_CHECK(IterAccess::size(l_constVec) == 5);

		MockVec<int> l_emptyVec(nullptr, 0);
		STL_TEST_CHECK(IterAccess::data(l_emptyVec) == nullptr);
		STL_TEST_CHECK(IterAccess::size(l_emptyVec) == 0);

		// A narrower m_Size widens to size_t without loss.
		MockNarrowSize l_narrow(m_storage, 0xFFFFFFFFu);
		STL_TEST_CHECK(IterAccess::size(l_narrow) == size_t{ 0xFFFFFFFFu });

		// C array layout: size is the array extent, data points at the array itself.
		MockArr<int, 8> l_arr;
		l_arr.at(0) = 7;
		l_arr.at(7) = 9;
		STL_TEST_CHECK(IterAccess::size(l_arr) == 8);
		STL_TEST_CHECK(IterAccess::data(l_arr) == &l_arr.at(0));
		STL_TEST_CHECK(IterAccess::data(l_arr)[7] == 9);

		// Writing through data() reaches the container's storage.
		IterAccess::data(l_vec)[2] = 33;
		STL_TEST_CHECK(m_storage[2] == 33);
		m_storage[2] = 30;
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
