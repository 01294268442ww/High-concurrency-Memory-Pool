#pragma once

#include "Common.h"

/*ObjectPoll是一个定长内存池，它是用来申请特定类型大小的内存池，例如int类型申请4字节
*/

template<class T>
class ObjectPoll
{
public:
	// 用户申请内存
	T* New()
	{
		T* obj = nullptr;
		// 优先向自由链表中获取内存
		if (_freeList)
		{
			// 头删
			void* next = *reinterpret_cast<void**>(_freeList);
			obj = reinterpret_cast<T*>(_freeList);
			_freeList = next;
		}
		else
		{
			// 当剩余内存数小于单个申请对象大小，就向堆申请128K
			/*因为使用内存的前4或者前8字节来存储下一块内存的地址,
			所以需要对齐到4字节或者8字节*/
#ifdef _WIN32
			size_t objectSize = max(sizeof(void*), sizeof(T));
#elif __linux__
			size_t objectSize = std::max(sizeof(void*), sizeof(T));
#endif

			assert(objectSize >= sizeof(void*));
			 
			if (_lastByte < objectSize)
			{
				_lastByte = 128 * 1024;// 获取128k内存
				_memory = reinterpret_cast<char*>(SystemAlloc(_lastByte >> 13));// 直接调用系统调用直接获取内存
				if (_memory == nullptr)
				{
					throw std::bad_alloc();
				}
			}


			obj = reinterpret_cast<T*>(_memory);// 获取_memeory头部的内存块
			_memory += objectSize;// _memory相后偏移objectSize字节
			_lastByte -= objectSize;// 更新_lastByte
		}

		// 申请内存完毕，手动调用构造函数完成对象初始化
		new(obj)T;// 定位new

		return obj;
	}
	// 用户回收内存, 回收并不归还给系统
	void Delete(T* obj)
	{
		assert(obj);

		// 手动调用析构函数
		obj->~T();

		// 使用头插
		*reinterpret_cast<void**>(obj) = _freeList;
		_freeList = obj;
	}

private:
	size_t _lastByte = 0;// _memory中剩余的空间大小
	char* _memory = nullptr;// 申请的大块内存起始位置
	void* _freeList = nullptr;// 回收的大块内存所组成的自由链表
};