/*
第六题

假设一棵平衡二叉树的每个结点都标明了平衡因子 bf，试设计算法，利用 bf 值求
平衡二叉树的高度。
    int Height(BSTree t)
    typedef struct node { int data; struct node *left,*right; } BiTNode,*BSTree;

关键点：AVL 树中每个结点的 bf = 左子树高 − 右子树高 ∈ {-1,0,1}，
并且我们知道 bf = hl − hr。还知道以该结点为根的树高 h = 1 + max(hl, hr)。
于是：
    若 bf = 1  -> hl = hr + 1  -> h = 1 + hl = 1 + hr + 1
    若 bf = 0  -> hl = hr      -> h = 1 + hl
    若 bf = -1 -> hr = hl + 1  -> h = 1 + hr = 1 + hl + 1
但仅凭一个 bf 无法单独确定 hl、hr 的绝对值，必须递归求子树高。
因此直接对左右子树递归求高、取 max+1 即可——bf 在这里的作用是：
可以**只递归较高的一侧**：由 bf 符号直接知道哪侧更高，
    bf = 1  -> 左子树更高 -> h = 1 + Height(t->left)
    bf = 0  -> 两侧等高   -> h = 1 + Height(t->left)
    bf = -1 -> 右子树更高 -> h = 1 + Height(t->right)
这样每层的递归量减半：T(n) = T(n/2) + O(1) = O(log n)，
而不用 bf 的朴素算法要 T(n) = T(n/2) + T(n/2) + O(1) = O(n)。
这正是本题"利用 bf 值"的意义所在。
*/

#include <iostream>
#include <cstdlib>
using namespace std;

typedef struct node {
    int data;
    int bf;                      // 平衡因子 = 左子树高 − 右子树高
    struct node *left, *right;
} BiTNode, *BSTree;

int Height(BSTree t)
{
    if (t == NULL) {
        return 0;                // 空树高为 0
    }
    if (t->bf >= 0) {
        // bf=0 两侧等高，bf=1 左更高：都只需递归左子树
        return 1 + Height(t->left);
    } else {
        // bf=-1 右更高：只递归右子树
        return 1 + Height(t->right);
    }
}

/* ---------- 以下为测试辅助 ---------- */

static BiTNode* NewNode(int d, int bf, BiTNode* l, BiTNode* r) {
    BiTNode* t = new BiTNode;
    t->data=d; t->bf=bf; t->left=l; t->right=r;
    return t;
}
static void Release(BSTree t) {
    if (!t) return;
    Release(t->left); Release(t->right); delete t;
}
// 朴素算法（对照用）：不利用 bf，两侧都递归
static int HeightNaive(BSTree t) {
    if (!t) return 0;
    int l = HeightNaive(t->left), r = HeightNaive(t->right);
    return 1 + (l > r ? l : r);
}

int main() {
    /*
      构造一棵 AVL 树（bf 已按定义标注）：
              30(0)
             /    \
          20(0)   40(0)
         /          \
       10(0)        50(0)
    */
    BSTree t = NewNode(30, 0,
                   NewNode(20, 0, NewNode(10,0,NULL,NULL), NULL),
                   NewNode(40, 0, NULL, NewNode(50,0,NULL,NULL)));

    cout << "利用 bf 求得高度 = " << Height(t) << endl;
    cout << "朴素算法对照高度 = " << HeightNaive(t) << endl;

    // 单结点
    BSTree one = NewNode(1, 0, NULL, NULL);
    cout << "单结点高度 = " << Height(one) << endl;

    // 只有左链：root bf=1
    BSTree left = NewNode(3, 1, NewNode(2, 1, NewNode(1,0,NULL,NULL), NULL), NULL);
    cout << "左链高度 = " << Height(left) << "（朴素="
         << HeightNaive(left) << "）" << endl;

    Release(t); Release(one); Release(left);
    return 0;
}
