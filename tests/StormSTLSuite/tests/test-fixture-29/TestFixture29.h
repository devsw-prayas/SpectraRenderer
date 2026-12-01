#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlMemOps.h>
#include "../StlTestSupport.h"

class TestFixture29 final
	: public Hades::Runtime::IFixture<TestFixture29, Hades::Runtime::NullDeviceAdapter> {
private:
	MoveChecker m_checker;
	static constexpr size_t kMaxSize = 300;
	static constexpr long long kDeltas[] = { 1, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 129, 257, 1000 };
	static constexpr size_t kBases[] = { 0, 1, 7, 31, 32, 33, 63 };

public:
	explicit TestFixture29(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {
		m_checker.allocate(MoveChecker::windowFor(kMaxSize, kMaxSize + 1000));
	}

	void executeImpl() noexcept {
		// Every size up to 300 crosses the small, window and body tiers on every backend. Each delta runs in
		// both directions, plus a pair of near-disjoint moves (distance n + 3) that take the memCopy path.
		for (size_t size = 0; size <= kMaxSize; ++size) {
			for (size_t base : kBases) {
				for (long long delta : kDeltas) {
					m_checker.check(size, delta, base);
					m_checker.check(size, -delta, base);
				}
				const long long disjoint = static_cast<long long>(size) + 3;
				m_checker.check(size, disjoint, base);
				m_checker.check(size, -disjoint, base);
			}
		}
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {
		m_checker.freeBuffers();
	}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
