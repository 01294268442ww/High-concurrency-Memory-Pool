#include "ThreadCache.h"
#include "CentralCache.h"

void* ThreadCache::Allocate(size_t size)
{
	assert(size <= MAX_BYTES);

	size_t aligNum = SizeClass::RoundUp(size);// 获取对齐数
	size_t index = SizeClass::Index(aligNum);// 获取桶所在的位置

	FreeList* list = &_freeLists[index];
	if (list->Empty())
	{
		// 向central cache获取内存
		return FetchFromCentralCache(index, aligNum);
	}
	else
	{
		return list->Pop();
	}
}

void ThreadCache::Deallocate(void* ptr, size_t aligNum)
{
	assert(ptr);
	assert(aligNum <= MAX_BYTES);

	size_t index = SizeClass::Index(aligNum);
	_freeLists[index].Push(ptr);

	if (_freeLists[index].Size() >= _freeLists[index].MaxSize())
	{
		ListTooLong(_freeLists[index], aligNum);
	}
}

// 传第二个参数原因：如果central cache 没有内存需要向 page cache 获取
void* ThreadCache::FetchFromCentralCache(size_t index, size_t size)
{
	// 慢增长算法,来确定一次向central cache 获取多少内存
#ifdef _WIN32
	size_t n = min(_freeLists[index].MaxSize(), SizeClass::NumMoveSize(size));
#elif __linux__
	size_t n = std::min(_freeLists[index].MaxSize(), SizeClass::NumMoveSize(size));
#endif 

	if (n == _freeLists[index].MaxSize())
	{
		_freeLists[index].MaxSize() += 1;
	}

	void* start = nullptr;
	void* end = nullptr;
	size_t reallyNum = CentralCache::GetInstance()->FetchRangeObj(start, end, n, size);

	assert(start);
	assert(end);
	assert(reallyNum > 0);

	// 获取了从[start, end]的大块空间

	if (reallyNum == 1)
	{
		assert(start == end);
		return start;
	}
	else
	{
		_freeLists[index].PushRange(NextObj(start), end, reallyNum - 1);
		return start;
	}
}

void ThreadCache::ListTooLong(FreeList& list, size_t aligNum)
{
	assert(aligNum <= MAX_BYTES);

	size_t size = list.MaxSize();

	void* start = nullptr;
	void* end = nullptr;

	list.PopRange(start, end, size);
	
	CentralCache::GetInstance()->ReleaseListToSpan(start, aligNum);
}
