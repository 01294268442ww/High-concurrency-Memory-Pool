#pragma once

#include "Common.h"
#include "RadixTree.h"

/*PageCache也是使用哈希表来实现
* 但是与前面的ThreadCache和CentralCache不同
(前面ThreadCache和CentralCache的映射规则相同，ThreadCache可以直接去对应桶的CentralCache获取内存)
*PageCache映射的以页为单位的大块内存
*/
class PageCache
{
public:

	PageCache(const PageCache&) = delete;
	PageCache& operator=(const PageCache&) = delete;

	static PageCache* GetInstance()
	{
		return &_inst;
	}

	void Lock()
	{
		_mtx.lock();
	}

	void UnLock()
	{
		_mtx.unlock();
	}


	Span* NewSpan(size_t k);// 获取k页span
	Span* MapObjectToSpan(void* obj);// 获取对象到span的映射
	void ReleaseSpanToPageCache(Span* span);// 释放空闲span回到page cache 并合并相邻span
	Span* IDToSpan(PAGE_ID id);// id到span的映射
	void SetMap(PAGE_ID id, Span* span);// 建立id到span的映射
private:
	PageCache() = default;

	static PageCache _inst;

private:
	std::mutex _mtx;
	//std::unordered_map<PAGE_ID, Span*> _idToSpan;
	RadixTree _idToSpan;
	SpanList _freeList[PAGE_NUM];
};