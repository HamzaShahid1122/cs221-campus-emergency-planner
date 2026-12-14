#ifndef STACK_H
#define STACK_H

template <typename T>
class Stack {
private:
    struct Node {
        T val;
        Node* next;
        Node(const T& v, Node* nxt = nullptr) {
            val = v;
            next = nxt;
        }
    };

    Node* head;
    int count;

public:
    Stack() {
        head = nullptr;
        count = 0;
    }

    ~Stack() {
        clear();
    }

    Stack(const Stack&) = delete;
    Stack& operator=(const Stack&) = delete;

    bool isEmpty() const {
        if (head == nullptr) {
            return true;
        } else {
            return false;
        }
    }

    int size() const {
        return count;
    }

    void push(const T& x) {
        Node* n = new Node(x, head);
        head = n;
        count++;
    }

    bool pop(T& out) {
        if (isEmpty()) return false;
        Node* temp = head;
        out = temp->val;
        head = temp->next;
        delete temp;
        count--;
        return true;
    }

    bool peek(T& out) const {
        if (isEmpty()) return false;
        out = head->val;
        return true;
    }

    void clear() {
        while (head != nullptr) {
            Node* temp = head;
            head = head->next;
            delete temp;
        }
        count = 0;
    }
};

#endif