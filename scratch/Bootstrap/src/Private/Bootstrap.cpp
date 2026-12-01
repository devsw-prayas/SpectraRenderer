#include "Bootstrap.h"

#include <CoriumFactory.h>
#include <CoriumThread.h>
#include <CoriumFrame.h>
#include <CoriumSync.h>
#include <StlMemOps.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <random>
#include <vector>

using namespace Corium::Core;
using namespace Corium::Core::Factory;
using namespace Corium::Core::Frame;
using namespace Corium::Core::Utils;
using namespace Corium::Runtime::Sync;

namespace {
	bool frameExample() {
		FrameStackDesc desc{};
		init(desc);
		validate(desc);

		int steps = 0;
		auto frame = NativeFrame::createFrame(makeClosure<void()>([&steps]() {
			++steps;
			NativeFrame::yieldToNative(this_frame::currentFrame(), true);
		}, 0), desc);

		DefaultThreadFactory factory{};
		const ThreadHandle handle = factory.createAndStart(makeClosure<void()>([&frame, &steps]() {
			NativeFrame::switchTo(this_frame::currentFrame(), frame.value(), false);
			++steps;
		}, 0), "Bootstrap Frame");

		const bool ok = NativeThread::joinThread(handle) && steps == 2;
		printf("[bootstrap] frame switch %s\n", ok ? "ok" : "FAILED");
		return ok;
	}

	bool latchExample() {
		constexpr uint32_t kWorkers = 4;
		CountDownLatch latch(kWorkers);
		std::atomic<uint32_t> done{ 0 };

		std::thread workers[kWorkers];
		for (auto& worker : workers)
			worker = std::thread([&] { done.fetch_add(1); latch.countDown(); });
		latch.await();
		for (auto& worker : workers) worker.join();

		const bool ok = done.load() == kWorkers;
		printf("[bootstrap] latch %s\n", ok ? "ok" : "FAILED");
		return ok;
	}

	bool exchangerExample() {
		Exchanger<uint32_t> exchanger;
		uint32_t fromThread = 0;
		std::thread partner([&] { fromThread = exchanger.exchange(2u); });
		const uint32_t fromMain = exchanger.exchange(1u);
		partner.join();

		const bool ok = fromMain == 2u && fromThread == 1u;
		printf("[bootstrap] exchanger %s\n", ok ? "ok" : "FAILED");
		return ok;
	}

	bool memMoveCheck() {
		std::vector<size_t> sizes;
		for (size_t n = 0; n <= 300; ++n) sizes.push_back(n);
		for (size_t n : { 511, 512, 513, 1000, 4095, 4096, 4097, 65537, 1 << 20, (8 << 20) + 33 }) sizes.push_back(n);
		const long long deltas[] = { 1, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 129, 257, 1000 };
		const size_t bases[] = { 0, 1, 7, 31, 32, 33, 63 };
		constexpr size_t guard = 64;

		std::mt19937 rng(1234);
		size_t pass = 0, fail = 0;
		for (size_t n : sizes) {
			// Overlapping moves in both directions, plus one disjoint move each way (memCopy / NT path).
			std::vector<long long> ds;
			for (long long d : deltas) { ds.push_back(d); ds.push_back(-d); }
			ds.push_back(static_cast<long long>(n) + 3);
			ds.push_back(-static_cast<long long>(n) - 3);

			for (long long delta : ds) {
				const size_t span = n + static_cast<size_t>(delta < 0 ? -delta : delta);
				std::vector<uint8_t> buf(span + 2 * guard + 64), ref;
				for (auto& b : buf) b = static_cast<uint8_t>(rng());
				for (size_t base : bases) {
					ref = buf;
					const size_t lo = guard + base;
					const size_t srcOff = delta > 0 ? lo : lo - delta;
					const size_t dstOff = delta > 0 ? lo + delta : lo;
					std::memmove(ref.data() + dstOff, ref.data() + srcOff, n);
					std::vector<uint8_t> got = buf;
					Stl::Memory::memMove(got.data() + dstOff, got.data() + srcOff, n);
					if (got == ref) ++pass;
					else if (fail++ < 10) printf("[bootstrap] memMove FAIL n=%zu delta=%lld base=%zu\n", n, delta, base);
				}
			}
		}
		printf("[bootstrap] memMove %zu pass / %zu fail\n", pass, fail);
		return fail == 0;
	}

	using MoveFn = void (*)(void*, const void*, size_t);
	void stdMove(void* d, const void* s, size_t n) { std::memmove(d, s, n); }
	void stlMove(void* d, const void* s, size_t n) { Stl::Memory::memMove(d, s, n); }

	// Median GiB/s over reps; each rep moves ~256 MiB worth of calls.
	double benchMove(MoveFn fn, uint8_t* dst, const uint8_t* src, size_t n) {
		const size_t calls = std::max<size_t>(1, (256ull << 20) / n);
		constexpr int reps = 15;
		for (size_t i = 0; i < calls / 4 + 1; ++i) fn(dst, src, n);
		double rates[reps];
		for (int r = 0; r < reps; ++r) {
			const auto t0 = std::chrono::steady_clock::now();
			for (size_t i = 0; i < calls; ++i) fn(dst, src, n);
			const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			rates[r] = double(calls) * double(n) / sec / double(1ull << 30);
		}
		std::sort(rates, rates + reps);
		return rates[reps / 2];
	}

	// Like benchMove, but call i works on region i % 16 (regions 64 KiB apart), so no call reads bytes the previous
	// call just stored: measures throughput without the store-to-load chain a repeated in-place move creates.
	double benchMoveSpread(MoveFn fn, uint8_t* dst, const uint8_t* src, size_t n) {
		constexpr size_t regions = 16, stride = 64 << 10;
		const size_t calls = std::max<size_t>(regions, (256ull << 20) / n / regions * regions);
		constexpr int reps = 15;
		for (size_t i = 0; i < calls / 4 + 1; ++i) fn(dst + (i % regions) * stride, src + (i % regions) * stride, n);
		double rates[reps];
		for (int r = 0; r < reps; ++r) {
			const auto t0 = std::chrono::steady_clock::now();
			for (size_t i = 0; i < calls; ++i) fn(dst + (i % regions) * stride, src + (i % regions) * stride, n);
			const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			rates[r] = double(calls) * double(n) / sec / double(1ull << 30);
		}
		std::sort(rates, rates + reps);
		return rates[reps / 2];
	}

	void memMoveBench() {
		// Logical CPU 2 = second P-core's first hyperthread on the i5-13450HX (P-cores are logical 0-11, E-cores 12-15).
		const DWORD_PTR prevMask = SetThreadAffinityMask(GetCurrentThread(), DWORD_PTR(1) << 2);
		const int prevPrio = GetThreadPriority(GetCurrentThread());
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
		printf("[bootstrap] pinned to logical CPU 2: %s\n", prevMask ? "ok" : "FAILED");

		const size_t sizes[] = { 64, 256, 4096, 32 << 10, 512 << 10, 8 << 20, 64 << 20 };
		std::vector<uint8_t> buf((128ull << 20) + 4096);
		for (size_t i = 0; i < buf.size(); ++i) buf[i] = static_cast<uint8_t>(i * 131);
		uint8_t* base = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(buf.data()) + 63) & ~uintptr_t(63)) + 1024;

		printf("[bootstrap] memMove bench, median GiB/s (std = MSVC CRT memmove)\n");
		printf("%10s | %-22s | %-22s | %-22s | %-22s | %-22s\n", "size", "fwd overlap d=8", "bwd overlap d=8", "fwd overlap d=n/2", "bwd overlap d=n/2", "disjoint");
		for (size_t n : sizes) {
			printf("%10zu", n);
			const size_t half = std::max<size_t>(n / 2, 1);
			const struct { size_t dstOff, srcOff; } cases[] = {
				{ 0, 8 }, { 8, 0 }, { 0, half }, { half, 0 }, { 0, n + 4096 },
			};
			for (const auto& c : cases) {
				const double sstd = benchMove(stdMove, base + c.dstOff, base + c.srcOff, n);
				const double sstl = benchMove(stlMove, base + c.dstOff, base + c.srcOff, n);
				char cell[64];
				snprintf(cell, sizeof(cell), "%6.1f vs %6.1f %+4.0f%%", sstl, sstd, (sstl / sstd - 1.0) * 100.0);
				printf(" | %-22s", cell);
			}
			printf("\n");
		}

		SetThreadPriority(GetCurrentThread(), prevPrio);
		if (prevMask) SetThreadAffinityMask(GetCurrentThread(), prevMask);
	}

	// Calibration sweeps for the memMove cutoffs: rep movsb start size (forward, large distance) and the
	// non-temporal distance floor (big sizes, distance sweep). Cells print "stl vs std +delta%".
	void memMoveCal(char v_Which) {
		const DWORD_PTR prevMask = SetThreadAffinityMask(GetCurrentThread(), DWORD_PTR(1) << 2);
		const int prevPrio = GetThreadPriority(GetCurrentThread());
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

		std::vector<uint8_t> buf((200ull << 20) + 4096);
		for (size_t i = 0; i < buf.size(); ++i) buf[i] = static_cast<uint8_t>(i * 131);
		uint8_t* base = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(buf.data()) + 63) & ~uintptr_t(63)) + 1024;

		auto l_cell = [&](size_t v_Dst, size_t v_Src, size_t v_N) {
			const double sstd = benchMove(stdMove, base + v_Dst, base + v_Src, v_N);
			const double sstl = benchMove(stlMove, base + v_Dst, base + v_Src, v_N);
			char cell[64];
			snprintf(cell, sizeof(cell), "%6.1f vs %6.1f %+4.0f%%", sstl, sstd, (sstl / sstd - 1.0) * 100.0);
			printf(" | %-22s", cell);
		};

		// BOOTSTRAP_CAL=1 runs only the first sweep, =2 only the second, =4 only the per-call ladder, anything else 1+2.
		if (v_Which == '4') {
			printf("[cal] per-call ns, fwd d=n/2: same bytes every call | rotating over 16 regions\n");
			printf("%6s | %8s %8s %8s | %8s %8s %8s\n", "size", "stl", "std", "diff", "stl", "std", "diff");
			for (size_t n = 256; n <= 2048; n += (n < 1024 ? 32 : 256)) {
				double ns[4];
				for (int k = 0; k < 2; ++k) {
					auto* const l_bench = k == 0 ? &benchMove : &benchMoveSpread;
					const double rStl = l_bench(stlMove, base, base + n / 2, n);
					const double rStd = l_bench(stdMove, base, base + n / 2, n);
					ns[2 * k] = double(n) / (rStl * double(1ull << 30)) * 1e9;
					ns[2 * k + 1] = double(n) / (rStd * double(1ull << 30)) * 1e9;
				}
				printf("%6zu | %8.2f %8.2f %+8.2f | %8.2f %8.2f %+8.2f\n", n, ns[0], ns[1], ns[0] - ns[1], ns[2], ns[3], ns[2] - ns[3]);
			}
		}
		if (v_Which != '2' && v_Which != '4') {
			printf("[cal] forward overlap, large distance (rep movsb cutoff)\n");
			printf("%10s | %-22s | %-22s | %-22s\n", "size", "fwd d=n/2", "fwd d=n/4", "fwd d=256");
			for (size_t n : { 512, 768, 1024, 1536, 2048, 3072, 4096, 6144, 8192, 12288, 16384, 32768 }) {
				printf("%10zu", n);
				l_cell(0, n / 2, n);
				l_cell(0, n / 4, n);
				l_cell(0, 256, n);
				printf("\n");
			}
		}
		if (v_Which != '1' && v_Which != '4') {
			printf("[cal] big overlapping moves, distance sweep (non-temporal distance floor)\n");
			printf("%10s %10s | %-22s | %-22s\n", "size", "dist", "fwd", "bwd");
			for (size_t n : { 8ull << 20, 16ull << 20, 64ull << 20 }) {
				for (size_t d : { 8ull, 64ull, 512ull, 4096ull, 32768ull, 262144ull, 512ull << 10, 1ull << 20, 1536ull << 10, 2ull << 20, n / 2 }) {
					printf("%10zu %10zu", n, d);
					l_cell(0, d, n);
					l_cell(d, 0, n);
					printf("\n");
				}
			}
		}

		SetThreadPriority(GetCurrentThread(), prevPrio);
		if (prevMask) SetThreadAffinityMask(GetCurrentThread(), prevMask);
	}

}

int bootstrapRun() {
	if (GetEnvironmentVariableA("BOOTSTRAP_BENCH", nullptr, 0) != 0) memMoveBench();
	if (GetEnvironmentVariableA("BOOTSTRAP_CAL", nullptr, 0) != 0) {
		char which[8] = {};
		GetEnvironmentVariableA("BOOTSTRAP_CAL", which, sizeof(which));
		memMoveCal(which[0]);
		return 0;
	}
	const bool ok = memMoveCheck() && frameExample() && latchExample() && exchangerExample();
	return ok ? 0 : 1;
}
