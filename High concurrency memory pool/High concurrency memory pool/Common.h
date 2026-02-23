#pragma once

#include <iostream>
#include <new>
#include <unordered_map>

#include <thread>
#include <mutex>
#include <atomic>

#include <cassert>


#ifdef _WIN32

#include <windows.h>

#elif __linux__

#include <unistd.h>
#include <algorithm>

#else

#error "Unknown compiler"

#endif

const size_t BUCKET_SIZE = 208;// 哈希表所需桶的个数
const size_t MAX_BYTES = 256 * 1024;// 在内存池中允许申请的最大内存,大于该内存的直接向堆申请
const size_t PAGE_NUM = 129;// PageCache所需要的桶的个数
const size_t PAGE_SHIFT = 13;// 2^13 = 8K

#ifdef _WIN64
	// 64位Windows
typedef unsigned long long PAGE_ID;
const int BITS = 64 - PAGE_SHIFT * 2;
#elif _WIN32
	// 32位Windows
typedef unsigned int PAGE_ID;
const int BITS = 32 - PAGE_SHIFT;
#elif __LP64__
	// 64位Linux
typedef unsigned long long PAGE_ID;
const int BITS = 64 - PAGE_SHIFT;
#elif __linux__ 
	// 32位Linux
typedef unsigned int PAGE_ID;
const int BITS = 32 - PAGE_SHIFT;
#endif // _WIN64


static inline void*& NextObj(void* obj)
{
	return *reinterpret_cast<void**>(obj);
}

inline static void* SystemAlloc(size_t kPage)
{
	void* ptr = nullptr;
#ifdef _WIN32
	ptr = VirtualAlloc(0, kPage << 13, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
	// brk mmap
	ptr = sbrk(kPage << 13);
#endif

	if (ptr == nullptr)
	{
		throw std::bad_alloc();
	}

	return ptr;
}

inline static void SystemFree(void* ptr)
{
#ifdef _WIN32
	VirtualFree(ptr, 0, MEM_RELEASE);
#else
	// sbrk unmmap
	int ret = brk(ptr);
	if (ret == -1)
	{
		std::cerr << "brk" << std::endl;
	}
#endif
}



// ThreadCache以及CentralCache都需要自由链表
// 双向循环链表
class FreeList
{
public:
	bool Empty() const
	{
		return _freeList == nullptr && _size == 0;
	}

	//头插
	void Push(void* obj)
	{
		assert(obj);

		NextObj(obj) = _freeList;
		_freeList = obj;
		_size++;
	}

	// 头删
	void* Pop()
	{
		assert(_size > 0);
		void* obj = _freeList;
		assert(obj);
		_freeList = NextObj(_freeList);

		_size--;

		return obj;
	}

	void PushRange(void* start, void* end, size_t n)
	{
		assert(start && end);

		NextObj(end) = _freeList;
		_freeList = start;
		_size += n;
	}

	void PopRange(void*& start, void*& end, size_t n)
	{
		assert(n <= _size);
		void* cur = _freeList;
		for (size_t i = 0; i < n - 1; i++)
		{
			cur = NextObj(cur);
		}

		start = _freeList;
		end = cur;

		_freeList = NextObj(end);
		NextObj(end) = nullptr;

		_size -= n;
	}

	size_t& MaxSize()
	{
		return _maxSize;
	}

	const size_t Size() const
	{
		return _size;
	}

private:
	void* _freeList = nullptr;
	size_t _size = 0;// 实际存储数据个数
	size_t _maxSize = 1;// 慢增长
};

// 不需要实例化对象,只是调用该类的函数
class SizeClass
{
public:
	// 控制在12%左右的内碎片浪费
	// [1,128]				8byte对齐		freelist[0,16)
	// [129,1024]			16byte对齐		freelist[16,72)
	// [1025,8*1024]		128byte对齐		freelist[72,128)
	// [8*1024+1,64*1024]	1024byte对齐	freelist[128,184)

	// 向上获取对齐数
	static inline size_t RoundUp(size_t bytes)
	{
		if (bytes <= 128)
		{
			return _RoundUp(bytes, 8);
		}
		else if (bytes <= 1024)
		{
			return _RoundUp(bytes, 16);
		}
		else if (bytes <= 8 * 1024)
		{
			return _RoundUp(bytes, 128);
		}
		else if (bytes <= 64 * 1024)
		{
			return _RoundUp(bytes, 1024);
		}
		else if (bytes <= 256 * 1024)
		{
			return _RoundUp(bytes, 8 * 1024);
		}
		else
		{
			return _RoundUp(bytes, 1 << PAGE_SHIFT);
		}
	}

	// 桶所在的下标
	static inline size_t Index(size_t aligNum)
	{
		static int group_array[4] = { 16, 56, 56, 56 };

		if (aligNum <= 128)
		{
			return _Index(aligNum, 3);
		}
		else if (aligNum <= 1024)
		{
			return _Index(aligNum - 128, 4) + group_array[0];
		}
		else if (aligNum <= 8 * 1024)
		{
			return _Index(aligNum - 1024, 7) + group_array[0] + group_array[1];
		}
		else if (aligNum <= 64 * 1024)
		{
			return _Index(aligNum - 8 * 1024, 10) + group_array[0] + group_array[1] + group_array[2];
		}

		assert(false);

		return -1;
	}

	// 一次向central cache 获取空间的数量
	// 最少获取2个
	// 最多获取512个
	static size_t NumMoveSize(size_t size)
	{
		assert(size > 0);

		int num = MAX_BYTES / size;
		if (num < 2)
		{
			num = 2;
		}
		else if (num > 512)
		{
			num = 512;
		}

		return num;
	}

	static size_t NumMovePage(size_t size)
	{
		size_t num = NumMoveSize(size);
		size_t npage = num * size;

		npage >>= PAGE_SHIFT;
		if (npage == 0)
			npage = 1;

		return npage;
	}

private:
	static inline size_t _RoundUp(size_t bytes, size_t aligNum)
	{
		return (bytes + aligNum - 1) & ~(aligNum - 1);
	}

	// align_shift = 对齐数是2的几次方
	static inline size_t _Index(size_t bytes, size_t align_shift)
	{
		return ((bytes + (1 << align_shift) - 1) >> align_shift) - 1;
	}
};

// 管理页的结构
struct Span
{
	PAGE_ID _id = 0;// 页号
	size_t _n = 0;// 管理页的数量
	// 双向循环链表
	Span* _next = nullptr;
	Span* _prev = nullptr;

	void* _list = nullptr;// 管理的大块内存
	size_t _useCount = 0;// 使用数量, 如果_useCount 为0，该span可能是刚申请，或者已经收回了所有空间
	size_t _objSize = 0;// 对象大小
	bool _isUsed = false;
};

static inline void SetSpan(Span* span, PAGE_ID id = 0, size_t n = 0, 
	void* list = nullptr, Span* next = nullptr, Span* prev = nullptr)
{
	span->_id = id;
	span->_n = n;
	span->_next = next;
	span->_prev = prev;
	span->_list = list;
}

class SpanList
{
public:
	SpanList()
		:_head(new Span())
	{
		_head->_next = _head;
		_head->_prev = _head;
	}

	// 类似于迭代器, 用来遍历每一个桶
	Span* Begin()
	{
		return _head->_next;
	}

	Span* End()
	{
		return _head;
	}

	void Lock()
	{
		_mtx.lock();
	}

	void UnLock()
	{
		_mtx.unlock();
	}

	void PushFront(Span* span)
	{
		Insert(Begin(), span);
	}

	Span* PopFront()
	{
		assert(!Empty());

		Span* front = _head->_next;
		Erase(front);
		
		return front;
	}

	bool Empty()
	{
		return _head->_next == _head;
	}

	void Insert(Span* pos, Span* span)
	{
		assert(pos && span);

		Span* prev = pos->_prev;

		prev->_next = span;
		span->_prev = prev;

		span->_next = pos;
		pos->_prev = span;
	}

	// 只是简单的将该span从链表中取出
	// 删除的span归还到page cache中
	void Erase(Span* pos)
	{
		assert(pos);

		Span* prev = pos->_prev;
		Span* next = pos->_next;

		prev->_next = next;
		next->_prev = prev;
	}

private:
	Span* _head = nullptr;
	std::mutex _mtx;
};