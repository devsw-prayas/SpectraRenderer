#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <type_traits>

#include "../StlIterMocks.h"
#include "../StlTestSupport.h"

namespace TestFixture34Checks {
	using namespace Stl::Iterable;
	using namespace StlIterMocks;

	// The element reference keeps the container's constness.
	static_assert(std::is_same_v<decltype(*std::declval<ContiguousIter<MockVec<int>>&>()), int&>);
	static_assert(std::is_same_v<decltype(*std::declval<ContiguousIter<const MockVec<int>>&>()), const int&>);
	static_assert(std::is_same_v<decltype(*std::declval<ReverseContiguousIter<const MockArr<int, 8>>&>()), const int&>);

	// ++ hands back the iterator, begin() is the iterator, end() is the shared sentinel.
	static_assert(std::is_same_v<decltype(++std::declval<ContiguousIter<MockVec<int>>&>()), ContiguousIter<MockVec<int>>&>);
	static_assert(std::is_same_v<decltype(std::declval<ContiguousIter<MockVec<int>>&>().begin()), ContiguousIter<MockVec<int>>>);
	static_assert(std::is_same_v<decltype(std::declval<ContiguousIter<MockVec<int>>&>().end()), IterEnd>);

	// The alias is the Reverse instantiation, not a separate type.
	static_assert(std::is_same_v<ReverseContiguousIter<MockVec<int>>, ContiguousIter<MockVec<int>, IterDir::Reverse>>);
	static_assert(sizeof(IterDir) == 1);
}

class TestFixture34 final
	: public Hades::Runtime::IFixture<TestFixture34, Hades::Runtime::NullDeviceAdapter> {
private:
	int m_storage[5]{ 10, 20, 30, 40, 50 };

public:
	explicit TestFixture34(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace Stl::Iterable;
		using namespace StlIterMocks;

		MockVec<int> l_vec(m_storage, 5);

		// Forward visits every element once, in order.
		{
			int l_expect[5]{ 10, 20, 30, 40, 50 };
			size_t l_n = 0;
			for (int& r_x : Iterate::on<ContiguousIter>(l_vec)) {
				STL_TEST_CHECK(l_n < 5);
				STL_TEST_CHECK(&r_x == &m_storage[l_n]);
				STL_TEST_CHECK(r_x == l_expect[l_n]);
				++l_n;
			}
			STL_TEST_CHECK(l_n == 5);
		}

		// Reverse visits every element once, last first, and never steps before the start.
		{
			size_t l_n = 0;
			for (int& r_x : Iterate::on<ReverseContiguousIter>(l_vec)) {
				STL_TEST_CHECK(l_n < 5);
				STL_TEST_CHECK(&r_x == &m_storage[4 - l_n]);
				++l_n;
			}
			STL_TEST_CHECK(l_n == 5);
		}

		// Writes through the iterator land in the container.
		for (int& r_x : Iterate::on<ContiguousIter>(l_vec)) {
			r_x += 1;
		}
		STL_TEST_CHECK(m_storage[0] == 11 && m_storage[4] == 51);
		for (int& r_x : Iterate::on<ReverseContiguousIter>(l_vec)) {
			r_x -= 1;
		}
		STL_TEST_CHECK(m_storage[0] == 10 && m_storage[4] == 50);

		// Empty, including a null data pointer: both directions start at the end.
		{
			MockVec<int> l_empty(nullptr, 0);
			STL_TEST_CHECK(Iterate::on<ContiguousIter>(l_empty) == IterEnd{});
			STL_TEST_CHECK(Iterate::on<ReverseContiguousIter>(l_empty) == IterEnd{});
			MockVec<int> l_emptyNonNull(m_storage, 0);
			size_t l_n = 0;
			for (int& r_x : Iterate::on<ContiguousIter>(l_emptyNonNull)) {
				(void)r_x;
				++l_n;
			}
			for (int& r_x : Iterate::on<ReverseContiguousIter>(l_emptyNonNull)) {
				(void)r_x;
				++l_n;
			}
			STL_TEST_CHECK(l_n == 0);
		}

		// One element: forward and reverse both see exactly it.
		{
			MockVec<int> l_one(m_storage + 2, 1);
			auto l_fwd = Iterate::on<ContiguousIter>(l_one);
			STL_TEST_CHECK(l_fwd != IterEnd{});
			STL_TEST_CHECK(*l_fwd == 30);
			STL_TEST_CHECK(++l_fwd == IterEnd{});
			auto l_rev = Iterate::on<ReverseContiguousIter>(l_one);
			STL_TEST_CHECK(IterEnd{} != l_rev);
			STL_TEST_CHECK(*l_rev == 30);
			STL_TEST_CHECK(IterEnd{} == ++l_rev);
		}

		// begin() is a copy: advancing it leaves the original where it was.
		{
			auto l_it = Iterate::on<ContiguousIter>(l_vec);
			auto l_copy = l_it.begin();
			++l_copy;
			STL_TEST_CHECK(*l_it == 10);
			STL_TEST_CHECK(*l_copy == 20);
		}

		// Const container: read-only walk over the same elements.
		{
			const MockVec<int>& l_constVec = l_vec;
			int l_sum = 0;
			for (const int& r_x : Iterate::on<ContiguousIter>(l_constVec)) {
				l_sum += r_x;
			}
			STL_TEST_CHECK(l_sum == 150);
			int l_last = 0;
			for (const int& r_x : Iterate::on<ReverseContiguousIter>(l_constVec)) {
				l_last = r_x;
			}
			STL_TEST_CHECK(l_last == 10);
		}

		// C array container: the extent is the walk length, in both directions.
		{
			MockArr<int, 8> l_arr;
			for (size_t i = 0; i < 8; ++i) {
				l_arr.at(i) = static_cast<int>(i * 3);
			}
			size_t l_n = 0;
			for (int& r_x : Iterate::on<ContiguousIter>(l_arr)) {
				STL_TEST_CHECK(r_x == static_cast<int>(l_n * 3));
				++l_n;
			}
			STL_TEST_CHECK(l_n == 8);
			l_n = 0;
			for (int& r_x : Iterate::on<ReverseContiguousIter>(l_arr)) {
				STL_TEST_CHECK(r_x == static_cast<int>((7 - l_n) * 3));
				++l_n;
			}
			STL_TEST_CHECK(l_n == 8);
		}

		// Wider element: steps are one element, not one byte.
		{
			double l_d[3]{ 1.5, 2.5, 3.5 };
			MockVec<double> l_dv(l_d, 3);
			double l_sum = 0.0;
			size_t l_n = 0;
			for (double& r_x : Iterate::on<ContiguousIter>(l_dv)) {
				l_sum += r_x;
				++l_n;
			}
			STL_TEST_CHECK(l_n == 3);
			STL_TEST_CHECK(l_sum == 7.5);
		}
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
