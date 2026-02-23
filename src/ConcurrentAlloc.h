#pragma once

#include "Common.h"
#include "ThreadCache.h"
#include "PageCache.h"

static void* ConcurrentAlloc(size_t size)
{
	// 大于256k直接去page cache获取
	if (size > MAX_BYTES)
	{
		size_t aligNum = SizeClass::RoundUp(size);// 获取对齐数
		size_t kpage = aligNum >> PAGE_SHIFT;
		PageCache::GetInstance()->Lock();
		Span* span = PageCache::GetInstance()->NewSpan(kpage);
		assert(span);
		span->_objSize = size;
		PageCache::GetInstance()->UnLock();
		void* memory = reinterpret_cast<void*>(span->_id << PAGE_SHIFT);
		
		return memory;
	}
	else
	{
		// 通过TLS 每个线程无锁的获取自己的专属的ThreadCache对象
		if (pTLSThreadCache == nullptr)
		{
			pTLSThreadCache = new ThreadCache;
		}

		return pTLSThreadCache->Allocate(size);
	}
}

/*
* 获取当前内存块所对应的span，如果span大于256k直接找page cache
*/
static void ConcurrentFree(void* ptr)
{
	assert(ptr);

	Span* span = PageCache::GetInstance()->MapObjectToSpan(ptr);
	size_t size = span->_objSize;

	if (size > MAX_BYTES)
	{
		PageCache::GetInstance()->Lock();
		PageCache::GetInstance()->ReleaseSpanToPageCache(span);
		PageCache::GetInstance()->UnLock();
	}
	else
	{
		pTLSThreadCache->Deallocate(ptr, size);
	}
}