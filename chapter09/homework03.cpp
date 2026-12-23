/*
第三题（ds09-v2(5).pptx 第 76 页，记录结构见第 6 页）
在闭区间 r[low..high] 中查找 k 的降序名次，未找到返回 0。
按快排思想原地划分为大于、等于、小于枢纽的三段。相同关键字并列，
名次为严格大于 k 的记录数加一。每次只处理可能含 k 的一侧。
*/
#include <iostream>
#include <utility>
using KeyType = int;
using InfoType = int;
struct ElemType {
    KeyType key;
    InfoType otherinfo;
};

int Index(ElemType r[], int low, int high, int k) {
    const int start = low;
    while (low <= high) {
        const int pivot = r[low].key;
        int left = low, i = low, right = high;
        while (i <= right) {
            if (r[i].key > pivot)
                std::swap(r[left++], r[i++]);
            else if (r[i].key < pivot)
                std::swap(r[i], r[right--]);
            else
                ++i;
        }
        // [left, right] 全等于 pivot，左边的记录都比它大。
        if (k == pivot) return left - start + 1;
        if (k > pivot) high = left - 1;
        else low = right + 1;
    }
    return 0;
}
// 随机排列下平均 O(n)，最坏 O(n²)，辅助空间 O(1)。
int main() {
    ElemType r[] = {{0,0}, {5,1}, {9,2}, {5,3}, {2,4}};
    for (int k : {9,5,2,7})
        std::cout << k << " -> " << Index(r,1,4,k) << '\n';
    return 0;
}
