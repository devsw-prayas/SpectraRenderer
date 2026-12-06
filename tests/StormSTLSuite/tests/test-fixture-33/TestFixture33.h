#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <type_traits>

#include "../StlIterMocks.h"
#include "../StlTestSupport.h"

// Iterate::on refuses an iterator that is not in the container's Tags with a static_assert,
// so that case cannot be a runtime test. To check it by hand, uncomment one line in
// executeImpl below; the build must fail with "Iterate::on: iterator not allowed ...":
//   Stl::Iterable::Iterate::on<StlIterMocks::MockStrayIter>(l_vec);   // not listed
//   Stl::Iterable::Iterate::on<StlIterMocks::MockIter>(l_empty);      // not iterable

namespace TestFixture33Checks {
	using namespace Stl::Iterable;
	using namespace StlIterMocks;

	// on<As>(ds) returns IteratorGuard<As<DS>> for the container as passed, const included.
	static_assert(std::is_same_v<decltype(Iterate::on<MockIter>(std::declval<MockVec<int>&>())), IteratorGuard<MockIter<MockVec<int>>>>);
	static_assert(std::is_same_v<decltype(Iterate::on<MockIter>(std::declval<const MockVec<int>&>())), IteratorGuard<MockIter<const MockVec<int>>>>);

	// A defaulted second parameter binds to on's one-parameter template, and so does an alias.
	static_assert(std::is_same_v<decltype(Iterate::on<MockDirIter>(std::declval<MockVec<int>&>())), IteratorGuard<MockDirIter<MockVec<int>, 0>>>);
	static_assert(std::is_same_v<decltype(Iterate::on<MockRevIter>(std::declval<MockVec<int>&>())), IteratorGuard<MockDirIter<MockVec<int>, 1>>>);
	static_assert(std::is_same_v<decltype(Iterate::on<MockRevIter>(std::declval<const MockVec<int>&>())), IteratorGuard<MockDirIter<const MockVec<int>, 1>>>);
}

class TestFixture33 final
	: public Hades::Runtime::IFixture<TestFixture33, Hades::Runtime::NullDeviceAdapter> {
private:
	int m_storage[4]{ 1, 2, 3, 4 };

public:
	explicit TestFixture33(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using Stl::Iterable::Iterate;
		using Stl::Iterable::IterAccess;
		using namespace StlIterMocks;

		MockVec<int> l_vec(m_storage, 4);
		const MockVec<int>& l_constVec = l_vec;
		MockEmpty l_empty;
		(void)l_empty;

		// The iterator is built over the very container passed in.
		auto l_it = Iterate::on<MockIter>(l_vec);
		STL_TEST_CHECK(&*l_it == &l_vec);
		STL_TEST_CHECK(IterAccess::data(*l_it) == m_storage);

		// Through a const container the iterator only gets read access.
		auto l_constIt = Iterate::on<MockIter>(l_constVec);
		STL_TEST_CHECK(&*l_constIt == &l_vec);
		static_assert(std::is_same_v<decltype(IterAccess::data(*l_constIt)), const int*>);
		STL_TEST_CHECK(IterAccess::data(*l_constIt)[3] == 4);

		// Alias and defaulted-parameter iterators reach the same container.
		auto l_fwd = Iterate::on<MockDirIter>(l_vec);
		auto l_rev = Iterate::on<MockRevIter>(l_vec);
		STL_TEST_CHECK(&*l_fwd == &l_vec);
		STL_TEST_CHECK(&*l_rev == &l_vec);

		// A C array container goes through the same entry point.
		MockArr<int, 8> l_arr;
		auto l_arrIt = Iterate::on<MockIter>(l_arr);
		STL_TEST_CHECK(&*l_arrIt == &l_arr);
		STL_TEST_CHECK(IterAccess::size(*l_arrIt) == 8);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
