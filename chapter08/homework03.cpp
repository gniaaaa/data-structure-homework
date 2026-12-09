/*
第三题

已知二叉排序树中某结点指针 p，其双亲结点指针为 fp，p 为 fp 的左孩子，
试编写算法删除 p 所指结点。
    typedef struct node { int data; struct node *left,*right; } BiTNode,*BiTree;
    void Delete(BiTree &root, BiTree p, BiTree fp);

思路：分三种情况
  1) p 无左子树：用 p 的右子树顶替 p 的位置（若 p 是 fp 左孩子，则 fp->left=p->right；
     特别地 p 可能是根，此时要改 root）。
  2) p 无右子树：用 p 的左子树顶替。
  3) p 左右子树都非空：取 p 的中序前驱 s（p 左子树中最右下的结点），
     用 s 的 data 覆盖 p->data，然后把问题转化为"删除 s"——s 必无右孩子，
     按情况 1/2 处理。这里用 s 的双亲 q 指引重接（s 可能有左孩子）。

下标说明：本题为纯指针操作，不涉及数组下标；compare 用 data 值。
*/

#include <iostream>
using namespace std;

typedef struct node {
    int data;
    struct node *left, *right;
} BiTNode, *BiTree;

void Delete(BiTree &root, BiTree p, BiTree fp)
{
    BiTree q, s;

    if (p->left == NULL) {                 // 情况1：无左子树，右子树顶替
        s = p->right;
        if (fp == NULL) {                  // p 是根
            root = s;
        } else if (fp->left == p) {
            fp->left = s;
        } else {
            fp->right = s;
        }
        delete p;
    } else if (p->right == NULL) {         // 情况2：无右子树，左子树顶替
        s = p->left;
        if (fp == NULL) {
            root = s;
        } else if (fp->left == p) {
            fp->left = s;
        } else {
            fp->right = s;
        }
        delete p;
    } else {                               // 情况3：左右子树都非空
        q = p;
        s = p->left;                       // 找中序前驱
        while (s->right != NULL) {
            q = s;
            s = s->right;
        }
        p->data = s->data;                 // 前驱值覆盖 p

        // 现在删除 s：s 无右孩子，最多有左孩子
        if (q == p) {                      // s 就是 p 的左孩子
            q->left = s->left;
        } else {
            q->right = s->left;
        }
        delete s;
    }
}

/* ---------------- 以下为测试辅助 ---------------- */

static BiTree NewNode(int d) {
    BiTree t = new BiTNode;
    t->data = d; t->left = t->right = NULL;
    return t;
}

// 插入（BST），返回新根；同时记录被删结点的双亲
static void Insert(BiTree &t, int d) {
    if (t == NULL) { t = NewNode(d); return; }
    if (d < t->data) Insert(t->left, d);
    else if (d > t->data) Insert(t->right, d);
}

// 找 key 的结点及其双亲
static BiTree Find(BiTree t, int key, BiTree &fp) {
    fp = NULL;
    while (t != NULL && t->data != key) {
        fp = t;
        t = (key < t->data) ? t->left : t->right;
    }
    return t;
}

static void InOrder(BiTree t) {
    if (t == NULL) return;
    InOrder(t->left);
    cout << t->data << ' ';
    InOrder(t->right);
}

static void Release(BiTree t) {
    if (!t) return;
    Release(t->left); Release(t->right); delete t;
}

int main() {
    // 构造 BST: 50 / (30, 70) / (20, 40, 60, 80)
    int a[] = {50,30,70,20,40,60,80};
    BiTree root = NULL;
    for (int x : a) Insert(root, x);

    cout << "初始中序: "; InOrder(root); cout << endl;

    BiTree fp = NULL;
    BiTree p = Find(root, 30, fp);          // p 是 fp(=50) 的左孩子
    cout << "删除 30（左右子树均非空，取前驱 20 替代）..." << endl;
    Delete(root, p, fp);
    cout << "删除后中序: "; InOrder(root); cout << endl;

    p = Find(root, 60, fp);
    cout << "删除 60（叶子）..." << endl;
    Delete(root, p, fp);
    cout << "删除后中序: "; InOrder(root); cout << endl;

    Release(root);
    return 0;
}
