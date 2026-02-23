#pragma once

#include "Common.h"
#include "ObjectPoll.h"
#include <cstring>

/*
* 设计为三层基数树结构
* 最后一层用来存value
*/

class RadixTree
{
private:

	static const int INTERIOR_BITS = (BITS + 2) / 3;// 获取分支节点的k占用的比特位, 向上取整
	static const int INTERIOR_LENGTH = 1 << INTERIOR_BITS;// 一层所占用的数据范围

	static const int LEAF_BITS = BITS - 2 * INTERIOR_BITS;// 获取叶子节点的k占用的比特位
	static const int LEAF_LENGTH = 1 << LEAF_BITS;//  一层所占用的数据范围

	struct Node
	{
		Node* ptrs[INTERIOR_LENGTH];
	};

	struct Leaf
	{
		Span* values[LEAF_LENGTH];
	};

	Node* _root = nullptr;
	// 内存池用来申请节点
	ObjectPoll<Node> allocatorNode;
	ObjectPoll<Leaf> allocatorLeaf;

	Node* NewNode()
	{
		Node* result = allocatorNode.New();
		if (result != nullptr)
		{
			memset(result, 0, sizeof(*result));
		}

		return result;
	}

public:

	RadixTree()
	{
		_root = NewNode();
	}

	void set(PAGE_ID key, Span* span)
	{
		const PAGE_ID i1 = key >> (LEAF_BITS + INTERIOR_BITS);// 第一层的位置
		const PAGE_ID i2 = (key >> LEAF_BITS) & (INTERIOR_LENGTH - 1);// 将其它位置为0，获取中间几位
		const PAGE_ID i3 = key & (LEAF_LENGTH - 1);

		if (_root->ptrs[i1] == nullptr)
		{
			_root->ptrs[i1] = NewNode();
		}
		if (_root->ptrs[i1]->ptrs[i2] == nullptr)
		{
			Leaf* leaf = allocatorLeaf.New();
			memset(leaf, 0, sizeof(*leaf));
			_root->ptrs[i1]->ptrs[i2] = reinterpret_cast<Node*>(leaf);
		}

		reinterpret_cast<Leaf*>(_root->ptrs[i1]->ptrs[i2])->values[i3] = span;
	}

	Span* get(PAGE_ID key)
	{
		const PAGE_ID i1 = key >> (LEAF_BITS + INTERIOR_BITS);// 第一层的位置
		const PAGE_ID i2 = (key >> LEAF_BITS) & (INTERIOR_LENGTH - 1);// 将其它位置为0，获取中间几位
		const PAGE_ID i3 = key & (LEAF_LENGTH - 1);

		if (key >> BITS > 0 || _root->ptrs[i1] == nullptr || _root->ptrs[i1]->ptrs[i2] == nullptr)
		{
			return nullptr;
		}

		return reinterpret_cast<Leaf*>(_root->ptrs[i1]->ptrs[i2])->values[i3];
	}
};