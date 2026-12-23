/*
第二题（ds09-v2(5).pptx 第 75 页）
对带头结点的单链表做简单选择排序。每趟从未排序部分摘下最小结点，
插在已排序部分之后。只改指针，附加信息随结点一起移动。
*/
#include <iostream>
using InfoType = int;
typedef struct node {
    int key;
    InfoType otherinfo;
    struct node *next;
} node, *pointer;

void selectsort(pointer &h) {
    for (pointer tail = h; tail && tail->next; tail = tail->next) {
        pointer prev = tail;
        for (pointer p = tail->next; p->next; p = p->next)
            if (p->next->key < prev->next->key)
                prev = p;
        if (prev == tail) continue;
        pointer smallest = prev->next;
        prev->next = smallest->next;
        smallest->next = tail->next;
        tail->next = smallest;
    }
}
// 比较 n(n-1)/2 次，辅助空间 O(1)。每次取第一个最小值，保持稳定。
int main() {
    node head{}, a{3,1,nullptr}, b{1,2,nullptr}, c{3,3,nullptr}, d{2,4,nullptr};
    pointer h = &head;
    head.next = &a;
    a.next = &b;
    b.next = &c;
    c.next = &d;
    selectsort(h);
    for (pointer p = h->next; p; p = p->next)
        std::cout << p->key << "(" << p->otherinfo << ") ";
    std::cout << '\n';
    return 0;
}
