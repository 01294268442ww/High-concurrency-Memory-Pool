#include "ObjectPoll.h"
#include "ConcurrentAlloc.h"

#include <iostream>
#include <vector>

#include <ctime>

struct TreeNode
{
    int _val;
    TreeNode* _left;
    TreeNode* _right;

    TreeNode()
        : _val(0), _left(nullptr), _right(nullptr)
    {
    }
};

void TestObjectPool()
{
    // 申请释放的轮次
    const size_t Rounds = 5;

    // 每轮申请释放多少次
    const size_t N = 100000;

    std::vector<TreeNode*> v1;
    v1.reserve(N);

    size_t begin1 = clock();
    for (size_t j = 0; j < Rounds; ++j)
    {
        for (int i = 0; i < N; ++i)
        {
            v1.push_back(new TreeNode);
        }
        for (int i = 0; i < N; ++i)
        {
            delete v1[i];
        }
        v1.clear();
    }

    size_t end1 = clock();

    std::vector<TreeNode*> v2;
    v2.reserve(N);

    ObjectPoll<TreeNode> TNPool;
    size_t begin2 = clock();
    for (size_t j = 0; j < Rounds; ++j)
    {
        for (int i = 0; i < N; ++i)
        {
            v2.push_back(TNPool.New());
        }
        for (int i = 0; i < N; ++i)
        {
            TNPool.Delete(v2[i]);
        }
        v2.clear();
    }
    size_t end2 = clock();

    std::cout << "new cost time:" << end1 - begin1 << std::endl;
    std::cout << "object pool cost time:" << end2 - begin2 << std::endl;
}

void TestAlloc()
{
    ConcurrentAlloc(1);
    ConcurrentAlloc(5);
    ConcurrentAlloc(8);
    ConcurrentAlloc(6);
    ConcurrentAlloc(3);
    ConcurrentAlloc(2);
    ConcurrentAlloc(7);
    ConcurrentAlloc(4);
}

void TestDeallocate()
{
    const int N = 100;
    std::vector<void*> v;
    for (size_t i = 0; i < N; i++)
    {
        void* ptr = ConcurrentAlloc(rand());
        printf("LWP :  %d  %p\n", std::this_thread::get_id(), ptr);
        v.emplace_back(ptr);
    }
    
    std::cout << "释放内存" << std::endl;
    for (const auto& e : v)
    {
        printf("LWP :  %d", std::this_thread::get_id());
        printf("  %p\n", e);
        ConcurrentFree(e);
    }
}

void BigAlloc()
{
    void* p1 = ConcurrentAlloc(257 * 1024);
    ConcurrentFree(p1);

    void* p2 = ConcurrentAlloc(129 * 8 * 1024);
    ConcurrentFree(p2);
}

void TestConcurrentAlloc2()
{
    for (size_t i = 0; i < 1024; ++i)
    {
        void* p1 = ConcurrentAlloc(6);
        std::cout << p1 << std::endl;
    }

    void* p2 = ConcurrentAlloc(8);
    std::cout << p2 << std::endl;
}

void TestThreadAlloc()
{
    std::thread t1(TestDeallocate);
    std::thread t2(TestDeallocate);

    t1.join();
    t2.join();
}

void MultiThreadAlloc1()
{
    std::vector<void*> v;
    for (size_t i = 0; i < 7; ++i)
    {
        void* ptr = ConcurrentAlloc(6);
        v.push_back(ptr);
        printf("%p\n", ptr);
    }

    for (auto e : v)
    {
        ConcurrentFree(e);
    }
}

void MultiThreadAlloc2()
{
    std::vector<void*> v;
    for (size_t i = 0; i < 7; ++i)
    {
        void* ptr = ConcurrentAlloc(16);
        v.push_back(ptr);
        printf("%p\n", ptr);
    }

    for (auto e : v)
    {
        ConcurrentFree(e);
    }
}


//int main()
//{
//    srand((long long)time(nullptr));
//    MultiThreadAlloc1();
//    MultiThreadAlloc2();
//    //TestObjectPool();
//    //TestAlloc();
//    //TestConcurrentAlloc2();
//    //TestDeallocate();
//    //BigAlloc();
//    return 0;
//}