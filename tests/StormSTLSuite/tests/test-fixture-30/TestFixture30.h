#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlMemOps.h>
#include "../StlTestSupport.h"

class TestFixture30 final
	: public Hades::Runtime::IFixture<TestFixture30, Hades::Runtime::NullDeviceAdapter> {
private:
	MoveChecker m_checker;
	static constexpr size_t kStreamSize = (24ull << 20) + 33;
	static constexpr size_t kSizes[] = { 511, 512, 513, 1000, 2047, 2048, 2049, 4095, 4096, 4097, 8191, 8192, 8193, 65537, 1 << 20, (8 << 20) + 33 };
	static constexpr long long kDeltas[] = { 1, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 129, 255, 256, 257, 1000 };
	static constexpr long long kStreamDeltas[] = { 1, 8, 33, 64, 257, 1000, (1 << 20) - 1, 1280 << 10, (1280 << 10) + 1, (2 << 20) + 33 };
	static constexpr size_t kBases[] = { 0, 1, 7, 31, 32, 33, 63 };
	static constexpr size_t kLargeBases[] = { 0, 33 };

public:
	explicit TestFixture30(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {
		m_checker.allocate(MoveChecker::windowFor(kStreamSize, kStreamSize / 2));
	}

	void executeImpl() noexcept {
		// Sizes around the rep movsb cutoffs (distance 256, 8 KiB) and into the unrolled body. Buffers of
		// 1 MiB and up only try two bases to keep the run short.
		for (size_t size : kSizes) {
			const long long half = static_cast<long long>(size / 2);
			const long long disjoint = static_cast<long long>(size) + 3;
			const bool large = size >= (1u << 20);
			for (size_t base : kBases) {
				if (large && base != kLargeBases[0] && base != kLargeBases[1]) continue;
				for (long long delta : kDeltas) {
					m_checker.check(size, delta, base);
					m_checker.check(size, -delta, base);
				}
				m_checker.check(size, half, base);
				m_checker.check(size, -half, base);
				m_checker.check(size, disjoint, base);
				m_checker.check(size, -disjoint, base);
			}
		}

		// 24 MiB exceeds 3/4 of any current LLC. Distances straddle the L2-sized streaming floor (1-2 MiB), so
		// both the temporal and the non-temporal body run on overlapping ranges.
		const long long half = static_cast<long long>(kStreamSize / 2);
		for (size_t base : kLargeBases) {
			for (long long delta : kStreamDeltas) {
				m_checker.check(kStreamSize, delta, base);
				m_checker.check(kStreamSize, -delta, base);
			}
			m_checker.check(kStreamSize, half, base);
			m_checker.check(kStreamSize, -half, base);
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
