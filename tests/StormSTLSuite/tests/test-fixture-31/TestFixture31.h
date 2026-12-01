#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlMemOps.h>
#include "../StlTestSupport.h"

class TestFixture31 final
	: public Hades::Runtime::IFixture<TestFixture31, Hades::Runtime::NullDeviceAdapter> {
private:
	MoveChecker m_checker;
	static constexpr size_t kSizes[] = { 0, 1, 15, 16, 17, 64, 255, 256, 257, 4096, 65537, 1 << 20 };
	static constexpr size_t kBases[] = { 0, 1, 33, 63 };

public:
	explicit TestFixture31(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {
		m_checker.allocate(MoveChecker::windowFor(1 << 20, 1000));
	}

	void executeImpl() noexcept {
		// Zero-size moves must not touch either side, whatever the distance.
		for (size_t base : kBases) {
			for (long long delta : { 1ll, 8ll, 64ll, 1000ll }) {
				m_checker.check(0, delta, base);
				m_checker.check(0, -delta, base);
			}
		}

		// A move onto itself must leave every byte as it was.
		for (size_t size : kSizes) {
			for (size_t base : kBases) {
				m_checker.check(size, 0, base);
			}
		}

		Stl::Memory::memMove(nullptr, nullptr, 0);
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
