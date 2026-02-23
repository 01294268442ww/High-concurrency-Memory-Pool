#pragma once

#include "Common.h"

// ThreadCache是一个哈希表结构,以8字节为单位向上增长
class ThreadCache
{
public:
	void* Allocate(size_t size);// 申请内存
	void Deallocate(void* ptr, size_t aligNum);// 释放内存
	void* FetchFromCentralCache(size_t index, size_t aligNum);// 向central cache 获取内存
	void ListTooLong(FreeList& list, size_t aligNum);// 单个桶过长，向central cache 释放
private:
	FreeList _freeLists[BUCKET_SIZE];
};

// ThreadCache是无锁的，使用TLS来解决
#ifdef _WIN32

static _declspec(thread) ThreadCache* pTLSThreadCache = nullptr;

#elif __linux__

static __thread ThreadCache* pTLSThreadCache = nullptr;

#endif