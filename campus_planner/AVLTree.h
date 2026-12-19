#ifndef AVLTREE_H
#define AVLTREE_H

#include <iostream>
#include <string>
#include <algorithm>

using namespace std;

/*
  AVL TREE   key = a unique ID, value = its index in the array

  Our IDs are added in sorted order, so a plain BST would become a
  straight line. The AVL rotates on the way back up and stays
  O(log n). NULL counts as height -1, so a leaf is 0.
*/

class AVLTree
{
	private:
		struct Node
		{
			int key, value, height;
			Node *left, *right;
			
			Node(int k, int v)
			{
				key = k;
				value = v;
				height = 0;              // a new node is a leaf
				left = right = NULL;
			}
		};
		
		Node *root;
		int count;
		int rotations;                   // shown in the demo
		bool verbose;
		string label;
		
		/* ==========================================================
		   SMALL HELPERS
		   ========================================================== */
		
		// NULL is -1, so a leaf works out to 0
		int nodeHeight(Node *n) const
		{
			return n == NULL ? -1 : n->height;
		}
		
		// left height - right height. Only -1, 0 and 1 are allowed.
		int balance(Node *n) const
		{
			return n == NULL ? 0 : nodeHeight(n->left) - nodeHeight(n->right);
		}
		
		void updateHeight(Node *n)
		{
			n->height = 1 + max(nodeHeight(n->left), nodeHeight(n->right));
		}
		
		/* ==========================================================
		   ROTATIONS
		   ========================================================== */
		
		/*
		   LEFT side too heavy. The left child comes up.
		
		          y                  x
		         / \                / \
		        x   C     ==>      A   y
		       / \                    / \
		      A   B                  B   C
		
		   In order it is still A x B y C, so the BST rule holds.
		*/
		Node *rightRotation(Node *y)
		{
			Node *x = y->left;
			Node *moved = x->right;          // changes parent
			
			x->right = y;
			y->left = moved;
			
			updateHeight(y);                 // y is lower now, fix it first
			updateHeight(x);
			
			rotations++;
			
			if (verbose)
			{
				cout<<"   ["<<label<<"] RIGHT rotation at node "<<y->key<<"\n";
			}
			
			return x;                        // x is the new top
		}
		
		// RIGHT side too heavy. Mirror image of the one above.
		Node *leftRotation(Node *x)
		{
			Node *y = x->right;
			Node *moved = y->left;
			
			y->left = x;
			x->right = moved;
			
			updateHeight(x);
			updateHeight(y);
			
			rotations++;
			
			if (verbose)
			{
				cout<<"   ["<<label<<"] LEFT rotation at node "<<x->key<<"\n";
			}
			
			return y;
		}
		
		// The four cases. Returns the new top, the caller stores it back.
		Node *rebalance(Node *n)
		{
			updateHeight(n);
			
			int b = balance(n);
			
			if (b > 1)                               // left too tall
			{
				if (balance(n->left) < 0)            // LR: straighten first
				{
					n->left = leftRotation(n->left);
				}
				
				return rightRotation(n);             // LL
			}
			
			if (b < -1)                              // right too tall
			{
				if (balance(n->right) > 0)           // RL: straighten first
				{
					n->right = rightRotation(n->right);
				}
				
				return leftRotation(n);              // RR
			}
			
			return n;
		}
		
		/* ==========================================================
		   RECURSIVE WORKERS
		   ========================================================== */
		
		// Normal BST insert, then rebalance every node on the way up
		Node *insert(Node *n, int key, int value, bool &ok)
		{
			if (n == NULL)
			{
				ok = true;
				return new Node(key, value);
			}
			
			if (key < n->key)
			{
				n->left = insert(n->left, key, value, ok);
			}
			else if (key > n->key)
			{
				n->right = insert(n->right, key, value, ok);
			}
			else
			{
				ok = false;              // duplicate ID -> change nothing
				return n;
			}
			
			return rebalance(n);
		}
		
		// Smallest key of a subtree is the leftmost node
		Node *minNode(Node *n) const
		{
			while (n->left != NULL)
			{
				n = n->left;
			}
			
			return n;
		}
		
		// The three delete cases, then rebalance on the way up
		Node *remove(Node *n, int key, bool &ok)
		{
			if (n == NULL)
			{
				return NULL;             // not in the tree
			}
			
			if (key < n->key)
			{
				n->left = remove(n->left, key, ok);
			}
			else if (key > n->key)
			{
				n->right = remove(n->right, key, ok);
			}
			else
			{
				ok = true;
				
				// 0 or 1 child -> the child takes its place
				if (n->left == NULL || n->right == NULL)
				{
					Node *child = n->left != NULL ? n->left : n->right;
					
					delete n;
					return child;
				}
				
				// 2 children -> copy the in order successor in,
				// then delete the successor from the right subtree
				Node *successor = minNode(n->right);
				
				n->key = successor->key;
				n->value = successor->value;
				n->right = remove(n->right, successor->key, ok);
			}
			
			return rebalance(n);
		}
		
		/* ==========================================================
		   TRAVERSALS AND CLEAN UP
		   ========================================================== */
		
		// Left -> Node -> Right, prints the keys sorted
		void inOrder(Node *n) const
		{
			if (n == NULL)
			{
				return;
			}
			
			inOrder(n->left);
			cout<<n->key<<" ";
			inOrder(n->right);
		}
		
		// Node first, so it shows the shape of the tree
		void preOrder(Node *n) const
		{
			if (n == NULL)
			{
				return;
			}
			
			cout<<n->key<<" ";
			preOrder(n->left);
			preOrder(n->right);
		}
		
		// Children first, which is the safe order for deleting
		void postOrder(Node *n) const
		{
			if (n == NULL)
			{
				return;
			}
			
			postOrder(n->left);
			postOrder(n->right);
			cout<<n->key<<" ";
		}
		
		// Tree on its side: root at the left, right subtree on top
		void printShape(Node *n, int depth) const
		{
			if (n == NULL)
			{
				return;
			}
			
			printShape(n->right, depth + 1);
			
			for (int i = 0; i < depth; i++)
			{
				cout<<"      ";
			}
			
			cout<<n->key<<" (h"<<n->height<<")\n";
			
			printShape(n->left, depth + 1);
		}
		
		// Children before parent, or we lose the pointers
		void destroy(Node *n)
		{
			if (n == NULL)
			{
				return;
			}
			
			destroy(n->left);
			destroy(n->right);
			delete n;
		}
		
		// BST order, correct heights, balance factors in -1..1
		bool isValid(Node *n, int low, int high) const
		{
			if (n == NULL)
			{
				return true;
			}
			
			if (n->key <= low || n->key >= high)
			{
				return false;
			}
			
			int lh = nodeHeight(n->left);
			int rh = nodeHeight(n->right);
			
			if (n->height != 1 + max(lh, rh) || lh - rh > 1 || lh - rh < -1)
			{
				return false;
			}
			
			return isValid(n->left, low, n->key) && isValid(n->right, n->key, high);
		}
		
	public:
		AVLTree()
		{
			root = NULL;
			count = 0;
			rotations = 0;
			verbose = false;
			label = "tree";
		}
		
		~AVLTree()
		{
			destroy(root);
		}
		
		// No copying: two trees would delete the same nodes
		AVLTree(const AVLTree &) = delete;
		AVLTree &operator=(const AVLTree &) = delete;
		
		/* ==========================================================
		   PUBLIC INTERFACE
		   ========================================================== */
		
		// false means the ID was already there
		bool insert(int key, int value)
		{
			bool ok = false;
			
			root = insert(root, key, value, ok);
			
			if (ok)
			{
				count++;
			}
			
			return ok;
		}
		
		// false means the ID was not there
		bool remove(int key)
		{
			bool ok = false;
			
			root = remove(root, key, ok);
			
			if (ok)
			{
				count--;
			}
			
			return ok;
		}
		
		// Iterative, no recursion. At most height steps, so O(log n).
		bool search(int key, int &value) const
		{
			Node *cur = root;
			
			while (cur != NULL)
			{
				if (key == cur->key)
				{
					value = cur->value;
					return true;
				}
				
				cur = key < cur->key ? cur->left : cur->right;
			}
			
			return false;
		}
		
		void inOrder() const   { inOrder(root); }
		void preOrder() const  { preOrder(root); }
		void postOrder() const { postOrder(root); }
		
		void printShape() const
		{
			if (root == NULL)
			{
				cout<<"   (empty tree)\n";
				return;
			}
			
			printShape(root, 0);
		}
		
		// the limits are just wider than any ID we use
		bool isValid() const { return isValid(root, -1000000000, 1000000000); }
		
		void clear()
		{
			destroy(root);
			root = NULL;
			count = 0;
		}
		
		bool isEmpty() const     { return root == NULL; }
		int size() const         { return count; }
		int treeHeight() const   { return nodeHeight(root); }  // empty is -1
		int getRotations() const { return rotations; }
		void resetRotations()    { rotations = 0; }
		
		void setLabel(const string &s) { label = s; }
		void setVerbose(bool v)        { verbose = v; }
};

#endif
