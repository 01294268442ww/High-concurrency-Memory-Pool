#include "PageCache.h"

PageCache PageCache::_inst;

ObjectPoll<Span> ObjSpan;

// 获取k个span
/*
* 先去第k个桶找，如果第k个桶为空，就去后面去找
*/
Span* PageCache::NewSpan(size_t k)
{
	assert(k > 0);

	// 大于128页直接去系统申请
	if (k > PAGE_NUM - 1)
	{
		//Span* span = new Span();
		Span* span = ObjSpan.New();
		void* memory = SystemAlloc(k);
		SetSpan(span, reinterpret_cast<PAGE_ID>(memory) >> PAGE_SHIFT, k, memory);

		PageCache::GetInstance()->SetMap(span->_id, span);

		return span;
	}

	if (!_freeList[k].Empty())
	{
		Span* span = _freeList[k].PopFront();

		for (size_t i = 0; i < span->_n; i++)
		{
			PageCache::GetInstance()->SetMap(span->_id + i, span);
		}

		return span;
	}

	// 走到这里，对应的桶没有span，需要从更大的桶切分出k个span
	for (size_t i = k + 1; i < PAGE_NUM; i++)
	{
		if (!_freeList[i].Empty())
		{
			// 获取大块span，进行切分
			Span* span = _freeList[i].PopFront();

			//Span* kSpan = new Span();
			Span* kSpan = ObjSpan.New();
			
			kSpan->_id = span->_id;
			kSpan->_n = k;

			span->_id += k;
			span->_n -= k;

			// 存储Span的首尾页号跟Span映射，方便page cache回收内存时进行的合并查找
			PageCache::GetInstance()->SetMap(span->_id, span);
			PageCache::GetInstance()->SetMap(span->_id + span->_n - 1, span);

			// 建立id和span的映射，方便central cache回收小块内存时，查找对应的span
			for (size_t i = 0; i < kSpan->_n; i++)
			{
				PageCache::GetInstance()->SetMap(kSpan->_id + i, kSpan);
			}

			_freeList[span->_n].PushFront(span);
			
			return kSpan;
		}
	}

	// 走到这个位置就说明后面没有大页的span了
	// 这时就去找堆要一个128页的span
	
	void* memory = SystemAlloc(PAGE_NUM - 1);// 申请128页的大块内存
	//Span* span = new Span();
	Span* span = ObjSpan.New();
	//SetSpan(span, reinterpret_cast<PAGE_ID>(memory) >> PAGE_SHIFT, PAGE_NUM - 1);
	span->_id = reinterpret_cast<PAGE_ID>(memory) >> PAGE_SHIFT;
	span->_n = PAGE_NUM - 1;

	_freeList[span->_n].PushFront(span);

	// 递归调用，重新去切分
	return NewSpan(k);
}

Span* PageCache::MapObjectToSpan(void* obj)
{
	assert(obj);

	// 第100页的起始地址
	// 100 * 8 * 1024
	PAGE_ID id = reinterpret_cast<PAGE_ID>(obj) >> PAGE_SHIFT;

	/*auto pos = _idToSpan.find(id);
	if (pos != _idToSpan.end())
	{
		return pos->second;
	}
	else
	{
		return nullptr;
	}*/
	return _idToSpan.get(id);
}

void PageCache::ReleaseSpanToPageCache(Span* span)
{
	assert(span);

	// 大于128 page的直接还给堆
	if (span->_n >= PAGE_NUM)
	{
		void* ptr = reinterpret_cast<void*>(span->_id << PAGE_SHIFT);
		SystemFree(ptr);
		//delete span;
		ObjSpan.Delete(span);

		return;
	}

	// 向前向后合并相邻且暂未使用的页，缓解内存碎片问题

	// 向前合并
	while (true)
	{
		PAGE_ID prevId = span->_id - 1;
		Span* prevSpan = IDToSpan(prevId);

		if (prevSpan == nullptr)
		{
			return;
		}

		if (prevSpan->_isUsed == true)
		{
			break;
		}

		// 合并出超过128页的span没办法管理，不合并了
		if (prevSpan->_n + span->_n > PAGE_NUM - 1)
		{
			break;
		}

		span->_id = prevSpan->_id;
		span->_n += prevSpan->_n;

		_freeList[prevSpan->_n].Erase(prevSpan);
		//delete prevSpan;
		ObjSpan.Delete(prevSpan);
	}

	// 向后合并
	while (true)
	{
		PAGE_ID nextId = span->_id + span->_n;
		Span* nextSpan = IDToSpan(nextId);

		if (nextSpan == nullptr)
		{
			break;
		}

		if (nextSpan->_isUsed == true)
		{
			break;
		}

		if (nextSpan->_n + span->_n > PAGE_NUM - 1)
		{
			break;
		}

		span->_n += nextSpan->_n;

		_freeList[nextSpan->_n].Erase(nextSpan);
		//delete nextSpan;
		ObjSpan.Delete(nextSpan);
	}

	// 释放span到page cache
	_freeList[span->_n].PushFront(span);
	span->_isUsed = false;

	// 建立映射关系
	PageCache::GetInstance()->SetMap(span->_id, span);
	PageCache::GetInstance()->SetMap(span->_id + span->_n - 1, span);
}

Span* PageCache::IDToSpan(PAGE_ID id)
{
	/*auto ret = _idToSpan.find(id);
	if (ret != _idToSpan.end())
	{
		return ret->second;
	}

	return nullptr;*/

	return _idToSpan.get(id);
}

inline void PageCache::SetMap(PAGE_ID id, Span* span)
{
	assert(span);

	//_idToSpan[id] = span;
	_idToSpan.set(id, span);
}
