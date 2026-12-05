#ifndef QUEUE_H
#define QUEUE_H

template  <typename T>
class queue{
    private:
    T* data;
    int capacity;
    int front;
    int count;
    public:
    queue(int cap):capacity(cap),front(0),count(0){
        data=new T[capacity];
    }
    ~queue(){
        delete[] data;
    }
    queue(const queue&)=delete;
    queue& operator=(const queue&)=delete;

    bool isEmpty()const{
        return count==0;
    }
    bool isfull(){
        return count==capacity;
    }
    int size()const{
        return count;
    }
    bool enqueue(const T& x){
        if(isfull())return false;
        int rear=(front+count) % capacity;
        data[rear]=x;
        count++;
        return true;
    }
    bool dequeue(T& out){
        if(isEmpty()) return false;
        out=data[front];
        front=(front+1) % capacity;
        count--;
        return true;
    }   
    bool peek(T& out) const{
        if(isEmpty()) return false;
        out=data[front];
        return true;
    }
};

#endif
