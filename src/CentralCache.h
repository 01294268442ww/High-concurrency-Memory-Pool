#pragma once
#include "Common.h"


// 单例模式,整个进程只有一份, 同时使用桶锁
class CentralCache
{
public:
	CentralCache(const CentralCache& cc) = delete;
	CentralCache& operator=(const CentralCache& cc) = delete;

	static CentralCache* GetInstance()
	{
		return &_inst;
	}

	// 从central cache 中获取一定数量的对象给thread cache
	size_t FetchRangeObj(void*& start, void*& end, size_t n, size_t byte_size);

	// 获取一个非空的span
	Span* GetOneSpan(SpanList* list, size_t byte_size);

	//将一定数量的空间释放到span中
	void ReleaseListToSpan(void* start, size_t aligNum);

private:
	CentralCache() = default;

private:
	static CentralCache _inst;// 单例模式，饿汉模式
	SpanList _spanList[BUCKET_SIZE];// 哈希桶
};
