#include "SpectraPlatformRuntime.h"
#define ALLOW_SYSCALL
#include "SpectraSyscalls.h"
#include "PlatformMemory.h"

#include "SpectraDiagnostics.h"
#include "InternalUtils.h"

namespace Spectra::Platform::Runtime::Memory {
	namespace {
		PlatformMemoryCapabilities g_MemoryCapabilities{};
		PlatformMemoryInfo g_MemoryInfo{};
		bool g_IsVmInitialized = false;

		bool hasLargePagePrivilege() {
			HANDLE token = nullptr;

			if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
				return false;

			LUID luid;
			if (!LookupPrivilegeValue(nullptr, SE_LOCK_MEMORY_NAME, &luid)) {
				CloseHandle(token);
				return false;
			}

			DWORD size = 0;
			GetTokenInformation(token, TokenPrivileges, nullptr, 0, &size);

			auto* buffer = static_cast<TOKEN_PRIVILEGES*>(malloc(size));

			if (!GetTokenInformation(token, TokenPrivileges, buffer, size, &size)) {
				free(buffer);
				CloseHandle(token);
				return false;
			}

			bool enabled = false;

			for (DWORD i = 0; i < buffer->PrivilegeCount; ++i) {
				auto& p = buffer->Privileges[i];

				if (p.Luid.LowPart == luid.LowPart &&
					p.Luid.HighPart == luid.HighPart) {
					enabled = (p.Attributes & SE_PRIVILEGE_ENABLED);
					break;
				}
			}

			free(buffer);
			CloseHandle(token);

			return enabled;
		}

		uint32_t getActiveNumaNodes() {
			ULONG highestNode = 0;

			if (!GetNumaHighestNodeNumber(&highestNode)) {
				return 1; // fallback: single node system
			}

			uint32_t activeCount = 0;

			for (ULONG node = 0; node <= highestNode; ++node) {
				ULONGLONG mask = 0;

				if (GetNumaNodeProcessorMask(static_cast<UCHAR>(node), &mask) && mask != 0) {
					activeCount++;
				}
			}

			return activeCount;
		}
	}

	void PlatformVirtualMemory::init() {
		if (g_IsVmInitialized) return;

		SYSTEM_INFO info{};
		GetSystemInfo(&info);
		g_MemoryInfo.m_AllocationGranularity = info.dwAllocationGranularity;
		g_MemoryInfo.m_PageSize = info.dwPageSize;

		ULONGLONG memKB = 0;
		if (!GetPhysicallyInstalledSystemMemory(&memKB)) {
			// TODO Stuff
		}
		g_MemoryInfo.m_TotalPhysicalMemory = memKB * 1024;

		MEMORYSTATUSEX status{};
		status.dwLength = sizeof(status);

		if (!GlobalMemoryStatusEx(&status)) {
			//TODO Stuff
		}
		g_MemoryInfo.m_AvailableMemory = status.ullAvailPhys;

		SIZE_T size = GetLargePageMinimum();

		g_MemoryCapabilities.m_LargePageSize = size;
		g_MemoryCapabilities.m_SupportsLargePages = (size != 0) && hasLargePagePrivilege();
		ULONG highestNode = 0;
		if (!GetNumaHighestNodeNumber(&highestNode)) {
			g_MemoryCapabilities.m_MaxNumaNodes = 1;
			g_MemoryCapabilities.m_SupportsNumaNodes = false;
			g_MemoryCapabilities.m_ActiveNumaNodes = 1;
		} else {
			g_MemoryCapabilities.m_MaxNumaNodes = highestNode + 1; // GetNumaHighestNodeNumber gives an index, the field is a count
			g_MemoryCapabilities.m_SupportsNumaNodes = true;
			g_MemoryCapabilities.m_ActiveNumaNodes = getActiveNumaNodes();
		}
		g_IsVmInitialized = true;
	}

	const PlatformMemoryInfo& PlatformVirtualMemory::getMemoryInfo() {
		return g_MemoryInfo;
	}

	const PlatformMemoryCapabilities& PlatformVirtualMemory::getMemoryCapabilities() {
		return g_MemoryCapabilities;
	}

	size_t PlatformVirtualMemory::queryAvailableMemory() {
		MEMORYSTATUSEX status{};
		status.dwLength = sizeof(status);

		if (!GlobalMemoryStatusEx(&status)) {
			//TODO Stuff
		}

		return static_cast<size_t>(status.ullAvailPhys);
	}

	size_t PlatformVirtualMemory::alignToPage(size_t v_Size) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return (v_Size + g_MemoryInfo.m_PageSize - 1) & (~(g_MemoryInfo.m_PageSize - 1));
	}

	size_t PlatformVirtualMemory::alignToGranularity(size_t v_Size) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return (v_Size + g_MemoryInfo.m_AllocationGranularity - 1) & (~(g_MemoryInfo.m_AllocationGranularity - 1));
	}

	void* PlatformVirtualMemory::alignPointerToPage(void* p_MemoryAddr) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		uintptr_t addr = reinterpret_cast<uintptr_t>(p_MemoryAddr);
		addr = (addr + g_MemoryInfo.m_PageSize - 1) & (~(g_MemoryInfo.m_PageSize - 1));
		return reinterpret_cast<void*>(addr);
	}

	void* PlatformVirtualMemory::alignPointerToGranularity(void* p_MemoryAddr) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		uintptr_t addr = reinterpret_cast<uintptr_t>(p_MemoryAddr);
		addr = (addr + g_MemoryInfo.m_AllocationGranularity - 1) & (~(g_MemoryInfo.m_AllocationGranularity - 1));
		return reinterpret_cast<void*>(addr);
	}

	bool PlatformVirtualMemory::isPageAligned(size_t v_Size) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return (v_Size & (g_MemoryInfo.m_PageSize - 1)) == 0;
	}

	bool PlatformVirtualMemory::isGranularityAligned(size_t v_Size) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return (v_Size & (g_MemoryInfo.m_AllocationGranularity - 1)) == 0;
	}

	bool PlatformVirtualMemory::isPointerPageAligned(void* p_MemoryAddr) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		uintptr_t addr = reinterpret_cast<uintptr_t>(p_MemoryAddr);
		return (addr & (g_MemoryInfo.m_PageSize - 1)) == 0;
	}

	bool PlatformVirtualMemory::isPointerGranularityAligned(void* p_MemoryAddr) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		uintptr_t addr = reinterpret_cast<uintptr_t>(p_MemoryAddr);
		return (addr & (g_MemoryInfo.m_AllocationGranularity - 1)) == 0;
	}

	size_t PlatformVirtualMemory::getLargePageSize() {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return g_MemoryCapabilities.m_LargePageSize;
	}

	bool PlatformVirtualMemory::supportsLargePages() {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return g_MemoryCapabilities.m_SupportsLargePages;
	}

	uint32_t PlatformVirtualMemory::getMaxNumaNodes() {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return g_MemoryCapabilities.m_MaxNumaNodes;
	}

	bool PlatformVirtualMemory::isValidNumaNode(uint32_t v_Node) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		return g_MemoryCapabilities.m_SupportsNumaNodes && v_Node < g_MemoryCapabilities.m_MaxNumaNodes;
	}

	void PlatformVirtualMemory::validateAlignment(const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		if (ro_Desc.m_State == MemoryState::UNINITIALIZED) {
			// TODO
		}

		if (ro_Desc.m_Size == 0 && ro_Desc.m_State != MemoryState::RELEASE) {
			// TODO
		}

		switch (ro_Desc.m_State) {
		case MemoryState::RESERVE: break; // Can be anything
		case MemoryState::COMMIT:
		case MemoryState::DECOMMIT:
		case MemoryState::RELEASE:
			{
				if (ro_Desc.m_TargetAddress == nullptr) {
					//TODO
				}
			}
			break;
		case MemoryState::UNINITIALIZED:
		case MemoryState::PROTECT:
			{
				// TODO
			}
		}

		if (ro_Desc.m_NumaNode != INVALID_NUMA_NODE) {
			if (!g_MemoryCapabilities.m_SupportsNumaNodes) {
				// TODO
			}

			if (ro_Desc.m_NumaNode >= g_MemoryCapabilities.m_MaxNumaNodes) {
				// TODO
			}
		}
	}

	void PlatformVirtualMemory::validateMemoryDesc(const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		switch (ro_Desc.m_State) {
		case MemoryState::RESERVE:
			if (ro_Desc.m_TargetAddress != nullptr &&
				!isPointerPageAligned(ro_Desc.m_TargetAddress)) {
				// TODO
			}

			if ((ro_Desc.m_Size & (g_MemoryInfo.m_AllocationGranularity - 1)) != 0) {
				// TODO
			}
			break;

		case MemoryState::COMMIT:
		case MemoryState::DECOMMIT:
			if (!isPointerPageAligned(ro_Desc.m_TargetAddress)) {
			}

			if ((ro_Desc.m_Size & (g_MemoryInfo.m_PageSize - 1)) != 0) {
				// TODO
			}
			break;

		case MemoryState::RELEASE:
			break;
		case MemoryState::UNINITIALIZED:
		case MemoryState::PROTECT:
			{
				//TODO
			}
		}
	}

	VirtualMemoryHandle PlatformVirtualMemory::reserve(const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		validateMemoryDesc(ro_Desc);
		validateAlignment(ro_Desc);

		if (ro_Desc.m_State != MemoryState::RESERVE) {
			// TODO
		}

		DWORD allocType = MEM_RESERVE;
		DWORD protect = PAGE_NOACCESS;

		if (ro_Desc.m_Flags == MemoryFlags::LARGE_PAGES && g_MemoryCapabilities.m_SupportsLargePages) {
			// MEM_LARGE_PAGES is only valid together with MEM_COMMIT, and the pages cannot be committed in part later.
			allocType |= MEM_COMMIT | MEM_LARGE_PAGES;
			protect = PAGE_READWRITE;
		}

		void* base = nullptr;

		if (g_MemoryCapabilities.m_SupportsNumaNodes && ro_Desc.m_NumaNode != INVALID_NUMA_NODE) {
			base = VirtualAllocExNuma(GetCurrentProcess(), ro_Desc.m_TargetAddress, ro_Desc.m_Size
									  , allocType, protect, ro_Desc.m_NumaNode);
		} else {
			base = VirtualAlloc(ro_Desc.m_TargetAddress, ro_Desc.m_Size, allocType, protect);
		}

		if (base == nullptr) {
			// TODO
		}

		VirtualMemoryHandle handle{};
		handle.m_TotalSize = ro_Desc.m_Size;
		handle.m_BaseAddress = base;
		return handle;
	}

	void PlatformVirtualMemory::commit(const VirtualMemoryHandle& ro_Handle, const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		validateAlignment(ro_Desc);
		validateMemoryDesc(ro_Desc);

		if (ro_Desc.m_State != MemoryState::COMMIT) {
			// TODO
		}

		if (!ro_Handle.m_BaseAddress || ro_Handle.m_TotalSize == 0) {
			// TODO
		}

		uintptr_t base = reinterpret_cast<uintptr_t>(ro_Handle.m_BaseAddress);
		uintptr_t target = reinterpret_cast<uintptr_t>(ro_Desc.m_TargetAddress);

		if (target < base || target + ro_Desc.m_Size > base + ro_Handle.m_TotalSize) {
			// TODO
		}

		DWORD protect = Internal::MemMappings::toWin32Protect(ro_Desc.m_Protect);

		void* result = VirtualAlloc(
			ro_Desc.m_TargetAddress,
			ro_Desc.m_Size,
			MEM_COMMIT,
			protect
		);

		if (!result) {
			// TODO
		}

#ifdef SPECTRA_BUILD_DEBUG
		if (result != ro_Desc.m_TargetAddress) {
			// TODO
		}
#endif
	}

	void PlatformVirtualMemory::decommit(const VirtualMemoryHandle& ro_Handle, const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);
		validateAlignment(ro_Desc);
		validateMemoryDesc(ro_Desc);

		if (ro_Desc.m_State != MemoryState::DECOMMIT) {
			// TODO
		}

		if (!ro_Handle.m_BaseAddress || ro_Handle.m_TotalSize == 0) {
			// TODO
		}

		uintptr_t base = reinterpret_cast<uintptr_t>(ro_Handle.m_BaseAddress);
		uintptr_t target = reinterpret_cast<uintptr_t>(ro_Desc.m_TargetAddress);

		if (target < base || target + ro_Desc.m_Size > base + ro_Handle.m_TotalSize) {
			// TODO
		}

		BOOL ok = VirtualFree(
			ro_Desc.m_TargetAddress,
			ro_Desc.m_Size,
			MEM_DECOMMIT
		);
		if (!ok) {
			// TODO
		}
	}

	void PlatformVirtualMemory::release(VirtualMemoryHandle& ro_Handle, const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);

		validateMemoryDesc(ro_Desc);
		validateAlignment(ro_Desc);

		if (ro_Desc.m_State != MemoryState::RELEASE) {
			// TODO
		}

		if (!ro_Handle.m_BaseAddress || ro_Handle.m_TotalSize == 0) {
			// TODO
		}

		if (ro_Desc.m_TargetAddress != ro_Handle.m_BaseAddress) {
			// TODO
		}

		if (ro_Desc.m_Size != 0) {
			// TODO
		}

		BOOL ok = VirtualFree(
			ro_Handle.m_BaseAddress,
			0,
			MEM_RELEASE
		);

		if (!ok) {
			// TODO
		}

		ro_Handle.m_BaseAddress = nullptr;
		ro_Handle.m_TotalSize = 0;
	}

	void PlatformVirtualMemory::protect(const VirtualMemoryHandle& ro_Handle, const VirtualMemoryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);

		validateMemoryDesc(ro_Desc);
		validateAlignment(ro_Desc);

		if (ro_Desc.m_State != MemoryState::PROTECT) {
		}

		if (!ro_Handle.m_BaseAddress || ro_Handle.m_TotalSize == 0) {
		}

		uintptr_t base = reinterpret_cast<uintptr_t>(ro_Handle.m_BaseAddress);
		uintptr_t target = reinterpret_cast<uintptr_t>(ro_Desc.m_TargetAddress);

		if (target < base || target + ro_Desc.m_Size > base + ro_Handle.m_TotalSize) {
		}

		DWORD protect = Internal::MemMappings::toWin32Protect(ro_Desc.m_Protect);

		DWORD oldProtect = 0;

		BOOL ok = VirtualProtect(
			ro_Desc.m_TargetAddress,
			ro_Desc.m_Size,
			protect,
			&oldProtect
		);

		if (!ok) {
		}

#ifdef SPECTRA_BUILD_DEBUG
		// Optional: sanity check/log oldProtect if needed
#endif
	}

	PageInfo PlatformVirtualMemory::query(const MemoryQueryDesc& ro_Desc) {
		SPECTRA_ASSERT(g_IsVmInitialized);

		if (ro_Desc.m_TargetAddress == nullptr) {
			// TODO
		}

		MEMORY_BASIC_INFORMATION mbi{};

		SIZE_T result = VirtualQuery(
			ro_Desc.m_TargetAddress,
			&mbi,
			sizeof(mbi)
		);

		if (result == 0) {
			// TODO
		}

		PageInfo info{};

		// Base + size
		info.m_PageBaseAddr = mbi.BaseAddress;
		info.m_RegionSize = mbi.RegionSize;

		info.m_State = Internal::MemMappings::fromWin32MemState(mbi.State);
		info.m_Protect = Internal::MemMappings::fromWin32Protect(mbi.Protect);

		info.m_NumaNode = 0;

		return info;
	}
}
namespace Spectra::Platform::Runtime::Memory {
	namespace {
		using VirtualAlloc2Fn = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
		using MapViewOfFile3Fn = PVOID(WINAPI*)(HANDLE, HANDLE, PVOID, ULONG64, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
		using UnmapViewOfFile2Fn = BOOL(WINAPI*)(HANDLE, PVOID, ULONG);

		struct PlaceholderApi {
			VirtualAlloc2Fn m_VirtualAlloc2 = nullptr;
			MapViewOfFile3Fn m_MapViewOfFile3 = nullptr;
			UnmapViewOfFile2Fn m_UnmapViewOfFile2 = nullptr;
		};

		const PlaceholderApi& placeholderApi() {
			static const PlaceholderApi s_api = [] {
				PlaceholderApi api;
				if (HMODULE kernelBase = GetModuleHandleW(L"kernelbase.dll")) {
					api.m_VirtualAlloc2 = reinterpret_cast<VirtualAlloc2Fn>(GetProcAddress(kernelBase, "VirtualAlloc2"));
					api.m_MapViewOfFile3 = reinterpret_cast<MapViewOfFile3Fn>(GetProcAddress(kernelBase, "MapViewOfFile3"));
					api.m_UnmapViewOfFile2 = reinterpret_cast<UnmapViewOfFile2Fn>(GetProcAddress(kernelBase, "UnmapViewOfFile2"));
				}
				return api;
			}();
			return s_api;
		}

		// Fills one NUMA parameter; returns how many parameters to pass.
		ULONG numaParameter(MEM_EXTENDED_PARAMETER& r_Parameter, uint32_t v_NumaNode) {
			if (v_NumaNode == UINT32_MAX) return 0;
			r_Parameter = {};
			r_Parameter.Type = MemExtendedParameterNumaNode;
			r_Parameter.ULong = v_NumaNode;
			return 1;
		}
	}

	bool PlatformPlaceholders::isSupported() {
		const PlaceholderApi& api = placeholderApi();
		return api.m_VirtualAlloc2 && api.m_MapViewOfFile3 && api.m_UnmapViewOfFile2;
	}

	void* PlatformPlaceholders::reserve(size_t v_Size, uint32_t v_NumaNode) {
		if (!isSupported()) return nullptr;
		MEM_EXTENDED_PARAMETER parameter;
		const ULONG count = numaParameter(parameter, v_NumaNode);
		return placeholderApi().m_VirtualAlloc2(GetCurrentProcess(), nullptr, v_Size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, count ? &parameter : nullptr, count);
	}

	bool PlatformPlaceholders::split(void* p_Base, size_t v_Size) {
		return VirtualFree(p_Base, v_Size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER) != 0;
	}

	bool PlatformPlaceholders::coalesce(void* p_Base, size_t v_Size) {
		return VirtualFree(p_Base, v_Size, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS) != 0;
	}

	bool PlatformPlaceholders::replaceWithReserve(void* p_Base, size_t v_Size, uint32_t v_NumaNode) {
		if (!isSupported()) return false;
		MEM_EXTENDED_PARAMETER parameter;
		const ULONG count = numaParameter(parameter, v_NumaNode);
		return placeholderApi().m_VirtualAlloc2(GetCurrentProcess(), p_Base, v_Size, MEM_RESERVE | MEM_REPLACE_PLACEHOLDER, PAGE_NOACCESS, count ? &parameter : nullptr, count) == p_Base;
	}

	bool PlatformPlaceholders::mapView(void* p_Section, uint64_t v_Offset, void* p_Base, size_t v_Size, bool v_Writable, uint32_t v_NumaNode) {
		if (!isSupported()) return false;
		MEM_EXTENDED_PARAMETER parameter;
		const ULONG count = numaParameter(parameter, v_NumaNode);
		return placeholderApi().m_MapViewOfFile3(static_cast<HANDLE>(p_Section), GetCurrentProcess(), p_Base, v_Offset, v_Size, MEM_REPLACE_PLACEHOLDER,
			v_Writable ? PAGE_READWRITE : PAGE_READONLY, count ? &parameter : nullptr, count) == p_Base;
	}

	bool PlatformPlaceholders::unmapView(void* p_Base) {
		return isSupported() && placeholderApi().m_UnmapViewOfFile2(GetCurrentProcess(), p_Base, MEM_PRESERVE_PLACEHOLDER) != 0;
	}

	bool PlatformPlaceholders::flushView(const void* p_Base, size_t v_Size) {
		return FlushViewOfFile(p_Base, v_Size) != 0;
	}

	bool PlatformPlaceholders::prefetch(const void* p_Base, size_t v_Size) {
		WIN32_MEMORY_RANGE_ENTRY range{ const_cast<void*>(p_Base), v_Size };
		return PrefetchVirtualMemory(GetCurrentProcess(), 1, &range, 0) != 0;
	}
}
