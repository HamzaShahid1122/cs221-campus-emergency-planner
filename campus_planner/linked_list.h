#ifndef LINKED_LIST_H
#define LINKED_LIST_H

template <typename T> //for every data type
class LinkedList {
public:
    struct Node { //public because planner uses it to move forward
        T data;
        Node* next;
        Node(const T& v, Node* nxt = nullptr) {
            data = v;
            next = nxt;
        }
    };

private:
    Node* head; // private so that chain dont break
    Node* tail; // easy to add at tail
    int count; // would have to count every node each time if not for it 

public:
    LinkedList() { // no garbage
        head = nullptr; 
        tail = nullptr;
        count = 0;
    }

    ~LinkedList() { //clean deletion
        clear();
    }

    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

    int size() const {
        return count;
    }

    Node* first() const {
        return head;
    }

    void pushback(const T& x) {
        Node* n = new Node(x, nullptr);
        if (head == nullptr) {
            head = tail = n;
        } else {
            tail->next = n;
            tail = n;
        }
        count++;
    }

    T* findbyid(int id) {
        for (Node* p = head; p != nullptr; p = p->next) {
            if (p->data.id == id) {
                return &p->data;
            }
        }
        return nullptr;
    }

    bool removebyid(int id) {
        Node* prev = nullptr;
        Node* curr = head;

        while (curr != nullptr && curr->data.id != id) {
            prev = curr;
            curr = curr->next;
        }

        if (curr == nullptr) {
            return false;
        }

        if (prev == nullptr) {
            head = curr->next;
        } else {
            prev->next = curr->next;
        }

        if (curr == tail) {
            tail = prev;
        }

        delete curr;
        count--;
        return true;
    }

    void clear() {
        while (head != nullptr) {
            Node* temp = head;
            head = head->next;
            delete temp;
        }
        tail = nullptr;
        count = 0;
    }
};

#endif