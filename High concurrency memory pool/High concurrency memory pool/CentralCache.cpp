#include "CentralCache.h"
#include "PageCache.h"

CentralCache CentralCache::_inst;

// 获取n个大小为byte_size的大块空间
size_t CentralCache::FetchRangeObj(void*& start, void*& end, size_t n, size_t byte_size)
{
	assert(byte_size <= MAX_BYTES);

	size_t index = SizeClass::Index(byte_size);

	// 访问临界资源，对访问的桶进行加锁
	// 任务量较大，不使用自旋锁

	_spanList[index].Lock();
	Span* span = GetOneSpan(&_spanList[index], byte_size);// 在对应的桶处获取一个span

	assert(span);
	assert(span->_list);

	// 获取n个对象，如果不够有多少拿多少
	size_t reallyNum = 1;
	start = span->_list;
	end = start;

	// 获取n块内存，需要走n - 1步
	for (size_t i = 0; i < n - 1 && NextObj(end); i++)
	{
		end = NextObj(end);
		reallyNum++;
	}

	span->_list = NextObj(end);
	NextObj(end) = nullptr;// 将end置空

	span->_isUsed = true;
	span->_objSize = byte_size;
	span->_useCount += reallyNum;

	_spanList[index].UnLock();

	return reallyNum;
}

// 获取一个非空的span
/*
* 获取K页的span
* 首先去第k个桶寻找是否有剩余span
* 如果没有，从k+1个桶向后寻找，直到找到最后一个桶
* 找到后，将该页切分为 k页 和 n - k页
* 获取k页之后，将n - k 页挂到第n - k这个桶
* 如果直到最后都没有找到剩余的span
* 就去向堆申请一个128页的span
*/
Span* CentralCache::GetOneSpan(SpanList* list, size_t byte_size)
{
	assert(list);

	Span* it = list->Begin();
	while (it != list->End())
	{
		if (it->_list != nullptr)
		{
			return it;
		}
		else
		{
			it = it->_next;
		}
	}

	PageCache::GetInstance()->Lock();
	// 走到这里没有空的span，需要从PageCache获取k页span
	Span* span = PageCache::GetInstance()->NewSpan(SizeClass::NumMovePage(byte_size));
	PageCache::GetInstance()->UnLock();

	// 获取切分的起始地址,终止地址
	char* start = reinterpret_cast<char*>(span->_id << PAGE_SHIFT);
	size_t bytes = span->_n << PAGE_SHIFT;
	char* end = start + bytes;

	// 这里只获取一块内存，剩下的挂在桶中
	span->_list = start;
	start += byte_size;
	void* tail = span->_list;

	// 切分成自由链表
	while (start < end)
	{
		NextObj(tail) = start;
		tail = NextObj(tail);
		start += byte_size;
	}
	NextObj(tail) = nullptr;

	// 将剩余空间头插到链表中
	list->PushFront(span);

	return span;
}

/*
* 遍历start直到走到空
* 将start恢复成几块span，判断该span的useCount是否为0
* 为零就释放该span到page cache
*/
void CentralCache::ReleaseListToSpan(void* start, size_t aligNum)
{
	assert(start);

	size_t index = SizeClass::Index(aligNum);

	_spanList[index].Lock();

	while (start)
	{
		void* next = NextObj(start);
		Span* span = PageCache::GetInstance()->MapObjectToSpan(start);

		// 将start头插进入span
		NextObj(start) = span->_list;
		span->_list = start;
		span->_useCount--;

		if (span->_useCount == 0)
		{
			_spanList[index].Erase(span);
			span->_next = span->_prev = nullptr;
			span->_list = nullptr;

			_spanList[index].UnLock();
			PageCache::GetInstance()->Lock();
			PageCache::GetInstance()->ReleaseSpanToPageCache(span);
			PageCache::GetInstance()->UnLock();
			_spanList[index].Lock();
		}

		start = next;
	}

	_spanList[index].UnLock();
}
