#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <type_traits>
#include <utility>

#include "../StlIterMocks.h"
#include "../StlTestSupport.h"

// The Debug trap itself (iterating after a bump) would kill the suite, so it is not tested here.

namespace TestFixture35Checks {
	using namespace Stl::Iterable;
	using namespace StlIterMocks;

	// Versioned only with a befriended uint32_t m_Version.
	static_assert(IterAccess::HasVersion<MockVerVec<int>>);
	static_assert(IterAccess::HasVersion<const MockVerVec<int>>);
	static_assert(!IterAccess::HasVersion<MockVec<int>>);
	static_assert(!IterAccess::HasVersion<MockWrongVersion>);
	static_assert(!IterAccess::HasVersion<MockVersionNoFriend>);
	static_assert(!IterAccess::HasVersion<MockEmpty>);
	static_assert(std::is_same_v<decltype(IterAccess::version(std::declval<const MockVerVec<int>&>())), const uint32_t*>);

	// The guard is the range: ++ and begin() hand back the guard, never the bare iterator.
	using Guard = IteratorGuard<ContiguousIter<MockVerVec<int>>>;
	static_assert(std::is_same_v<decltype(++std::declval<Guard&>()), Guard&>);
	static_assert(std::is_same_v<decltype(std::declval<Guard&>().begin()), Guard>);
	static_assert(std::is_same_v<decltype(std::declval<Guard&>().end()), IterEnd>);
	static_assert(std::is_same_v<decltype(*std::declval<Guard&>()), int&>);
	static_assert(std::is_same_v<decltype(*std::declval<IteratorGuard<ContiguousIter<const MockVerVec<int>>>&>()), const int&>);

	// Release adds nothing on top of the iterator.
#if !STL_BUILD_DEBUG
	static_assert(sizeof(Guard) == sizeof(ContiguousIter<MockVerVec<int>>));
#endif

	// Lvalues bind, temporaries (const or not) hit the deleted overload.
	template<typename D>
	concept OnTakesLvalue = requires(D& r_Ds) { Iterate::on<ContiguousIter>(r_Ds); };
	template<typename D>
	concept OnTakesConstTemp = requires { Iterate::on<ContiguousIter>(std::declval<const D&&>()); };
	template<typename D>
	concept OnTakesTemp = requires { Iterate::on<ContiguousIter>(std::declval<D&&>()); };

	static_assert(OnTakesLvalue<MockVerVec<int>>);
	static_assert(OnTakesLvalue<const MockVerVec<int>>);
	static_assert(!OnTakesConstTemp<MockVerVec<int>>);
	static_assert(!OnTakesTemp<MockVerVec<int>>);
}

class TestFixture35 final
	: public Hades::Runtime::IFixture<TestFixture35, Hades::Runtime::NullDeviceAdapter> {
private:
	int m_storage[5]{ 10, 20, 30, 40, 50 };

public:
	explicit TestFixture35(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace Stl::Iterable;
		using namespace StlIterMocks;

		// The walk below writes through the elements; start every run from the same values.
		int l_init[5]{ 10, 20, 30, 40, 50 };
		for (int l_i = 0; l_i < 5; ++l_i) {
			m_storage[l_i] = l_init[l_i];
		}

		auto l_sum = [](auto&& u_Range) noexcept {
			int l_total = 0;
			for (auto& r_x : u_Range) {
				l_total += r_x;
			}
			return l_total;
		};

		MockVerVec<int> l_vec(m_storage, 5);

		// An untouched versioned container walks normally, both directions.
		STL_TEST_CHECK(l_sum(Iterate::on<ContiguousIter>(l_vec)) == 150);
		STL_TEST_CHECK(l_sum(Iterate::on<ReverseContiguousIter>(l_vec)) == 150);

		// After a structural change a fresh iterator snapshots the new version.
		l_vec.bump();
		STL_TEST_CHECK(l_sum(Iterate::on<ContiguousIter>(l_vec)) == 150);
		l_vec.resize(3);
		STL_TEST_CHECK(l_sum(Iterate::on<ContiguousIter>(l_vec)) == 60);

		// Element writes are not structural: walking and writing through the same guard is fine.
		for (int& r_x : Iterate::on<ContiguousIter>(l_vec)) {
			r_x += 1;
		}
		STL_TEST_CHECK(m_storage[0] == 11 && m_storage[2] == 31 && m_storage[3] == 40);

		// begin() copies the snapshot along with the position.
		{
			auto l_guard = Iterate::on<ContiguousIter>(l_vec);
			++l_guard;
			auto l_copy = l_guard.begin();
			STL_TEST_CHECK(*l_copy == 21);
			++l_copy;
			STL_TEST_CHECK(*l_copy == 31);
			++l_copy;
			STL_TEST_CHECK(l_copy == IterEnd{});
		}

		// Through a const container.
		const MockVerVec<int>& l_constVec = l_vec;
		STL_TEST_CHECK(l_sum(Iterate::on<ContiguousIter>(l_constVec)) == 63);

		// An unversioned container goes through the same guard with no check.
		MockVec<int> l_plain(m_storage, 5);
		STL_TEST_CHECK(l_sum(Iterate::on<ContiguousIter>(l_plain)) == 153);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
