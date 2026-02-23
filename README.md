# High concurrency memory pool

#### 介绍
Google tcmalloc 的简化版本

#### 软件架构
软件架构说明

主要分为三层：
1.thread cache：线程缓存是每个线程独有的，用于小于64k的内存的分配，线程从这里申请
内存不需要加锁，每个线程独享一个cache，这也就是这个并发线程池高效的地方。

2. central cache：中心缓存是所有线程所共享，thread cache是按需从central cache中获
取的对象。central cache周期性的回收thread cache中的对象，避免一个线程占用了太多的
内存，而其他线程的内存吃紧。达到内存分配在多个线程中更均衡的按需调度的目的。
central cache是存在竞争的，所以从这里取内存对象是需要加锁，不过一般情况下在这里取
内存对象的效率非常高，所以这里竞争不会很激烈。

3. page cache：页缓存是在central cache缓存上面的一层缓存，存储的内存是以页为单位存
储及分配的，central cache没有内存对象时，从page cache分配出一定数量的page，并切
割成定长大小的小块内存，分配给central cache。page cache会回收central cache满足条
件的span对象，并且合并相邻的页，组成更大的页，缓解内存碎片的问题。