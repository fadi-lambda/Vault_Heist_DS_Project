#pragma once

#include <cstddef>
#include <initializer_list>
#include <utility>

namespace EscapeNetwork {

// =============================================================================
// DynArray<T> — Hand-written dynamic array (replaces std::vector)
// =============================================================================
template <typename T>
class DynArray {
private:
    T* data_;
    size_t size_;
    size_t capacity_;

    void growTo(size_t newCap) {
        T* next = new T[newCap];
        for (size_t i = 0; i < size_; ++i) {
            next[i] = std::move(data_[i]);
        }
        delete[] data_;
        data_ = next;
        capacity_ = newCap;
    }

public:
    DynArray() : data_(nullptr), size_(0), capacity_(0) {}

    explicit DynArray(size_t count) : data_(nullptr), size_(0), capacity_(0) {
        if (count > 0) {
            data_ = new T[count]();
            size_ = count;
            capacity_ = count;
        }
    }

    DynArray(size_t count, const T& value) : data_(nullptr), size_(0), capacity_(0) {
        if (count > 0) {
            data_ = new T[count];
            for (size_t i = 0; i < count; ++i) {
                data_[i] = value;
            }
            size_ = count;
            capacity_ = count;
        }
    }

    DynArray(std::initializer_list<T> init) : data_(nullptr), size_(0), capacity_(0) {
        const size_t count = init.size();
        if (count > 0) {
            data_ = new T[count];
            size_t i = 0;
            for (const T& v : init) {
                data_[i++] = v;
            }
            size_ = count;
            capacity_ = count;
        }
    }

    DynArray(const T* first, const T* last) : data_(nullptr), size_(0), capacity_(0) {
        if (first && last && last > first) {
            const size_t count = static_cast<size_t>(last - first);
            data_ = new T[count];
            for (size_t i = 0; i < count; ++i) {
                data_[i] = first[i];
            }
            size_ = count;
            capacity_ = count;
        }
    }

    DynArray(const DynArray& other) : data_(nullptr), size_(0), capacity_(0) {
        if (other.size_ > 0) {
            data_ = new T[other.size_];
            for (size_t i = 0; i < other.size_; ++i) {
                data_[i] = other.data_[i];
            }
            size_ = other.size_;
            capacity_ = other.size_;
        }
    }

    DynArray(DynArray&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    DynArray& operator=(const DynArray& other) {
        if (this == &other) {
            return *this;
        }
        T* next = nullptr;
        if (other.size_ > 0) {
            next = new T[other.size_];
            for (size_t i = 0; i < other.size_; ++i) {
                next[i] = other.data_[i];
            }
        }
        delete[] data_;
        data_ = next;
        size_ = other.size_;
        capacity_ = other.size_;
        return *this;
    }

    DynArray& operator=(DynArray&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        delete[] data_;
        data_ = other.data_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
        return *this;
    }

    ~DynArray() {
        delete[] data_;
    }

    size_t size() const { return size_; }
    size_t capacity() const { return capacity_; }
    bool empty() const { return size_ == 0; }
    T* data() { return data_; }
    const T* data() const { return data_; }

    T& operator[](size_t idx) { return data_[idx]; }
    const T& operator[](size_t idx) const { return data_[idx]; }

    T& front() { return data_[0]; }
    const T& front() const { return data_[0]; }
    T& back() { return data_[size_ - 1]; }
    const T& back() const { return data_[size_ - 1]; }

    T* begin() { return data_; }
    const T* begin() const { return data_; }
    T* end() { return data_ + size_; }
    const T* end() const { return data_ + size_; }

    void clear() {
        size_ = 0;
    }

    void reserve(size_t newCap) {
        if (newCap > capacity_) {
            growTo(newCap);
        }
    }

    void resize(size_t newSize) {
        if (newSize > capacity_) {
            growTo(newSize);
        }
        for (size_t i = size_; i < newSize; ++i) {
            data_[i] = T();
        }
        size_ = newSize;
    }

    void resize(size_t newSize, const T& val) {
        T copy = val;
        if (newSize > capacity_) {
            growTo(newSize);
        }
        for (size_t i = size_; i < newSize; ++i) {
            data_[i] = copy;
        }
        size_ = newSize;
    }

    void assign(size_t count, const T& val) {
        T copy = val;
        if (count > capacity_) {
            delete[] data_;
            data_ = new T[count];
            capacity_ = count;
        }
        for (size_t i = 0; i < count; ++i) {
            data_[i] = copy;
        }
        size_ = count;
    }

    void push_back(const T& val) {
        if (size_ == capacity_) {
            T copy = val;
            const size_t nextCap = (capacity_ == 0) ? 4 : capacity_ * 2;
            growTo(nextCap);
            data_[size_++] = std::move(copy);
        } else {
            data_[size_++] = val;
        }
    }

    void push_back(T&& val) {
        if (size_ == capacity_) {
            T copy = std::move(val);
            const size_t nextCap = (capacity_ == 0) ? 4 : capacity_ * 2;
            growTo(nextCap);
            data_[size_++] = std::move(copy);
        } else {
            data_[size_++] = std::move(val);
        }
    }

    template <typename... Args>
    T& emplace_back(Args&&... args) {
        if (size_ == capacity_) {
            const size_t nextCap = (capacity_ == 0) ? 4 : capacity_ * 2;
            growTo(nextCap);
        }
        data_[size_] = T(std::forward<Args>(args)...);
        return data_[size_++];
    }

    void pop_back() {
        if (size_ > 0) {
            --size_;
        }
    }

    T* insert(T* pos, const T& val) {
        const size_t idx = (pos && data_) ? static_cast<size_t>(pos - data_) : size_;
        T copy = val;
        if (size_ == capacity_) {
            const size_t nextCap = (capacity_ == 0) ? 4 : capacity_ * 2;
            growTo(nextCap);
        }
        for (size_t i = size_; i > idx; --i) {
            data_[i] = std::move(data_[i - 1]);
        }
        data_[idx] = std::move(copy);
        ++size_;
        return data_ + idx;
    }

    void insert(T* pos, const T* first, const T* last) {
        if (!first || !last || last <= first) {
            return;
        }
        const size_t count = static_cast<size_t>(last - first);
        const size_t idx = (pos && data_) ? static_cast<size_t>(pos - data_) : size_;
        DynArray<T> temp(first, last);
        if (size_ + count > capacity_) {
            size_t nextCap = (capacity_ == 0) ? 4 : capacity_;
            while (nextCap < size_ + count) {
                nextCap *= 2;
            }
            growTo(nextCap);
        }
        for (size_t i = size_; i > idx; --i) {
            data_[i + count - 1] = std::move(data_[i - 1]);
        }
        for (size_t i = 0; i < count; ++i) {
            data_[idx + i] = std::move(temp[i]);
        }
        size_ += count;
    }

    bool operator==(const DynArray& other) const {
        if (size_ != other.size_) {
            return false;
        }
        for (size_t i = 0; i < size_; ++i) {
            if (!(data_[i] == other.data_[i])) {
                return false;
            }
        }
        return true;
    }

    bool operator!=(const DynArray& other) const {
        return !(*this == other);
    }
};

// =============================================================================
// Queue<T> — Hand-written circular-buffer FIFO queue (replaces std::queue/deque)
// =============================================================================
template <typename T>
class Queue {
private:
    T* data_;
    size_t head_;
    size_t count_;
    size_t capacity_;

    void grow() {
        const size_t nextCap = (capacity_ == 0) ? 8 : capacity_ * 2;
        T* next = new T[nextCap];
        for (size_t i = 0; i < count_; ++i) {
            next[i] = std::move(data_[(head_ + i) % capacity_]);
        }
        delete[] data_;
        data_ = next;
        head_ = 0;
        capacity_ = nextCap;
    }

public:
    Queue() : data_(nullptr), head_(0), count_(0), capacity_(0) {}

    ~Queue() {
        delete[] data_;
    }

    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    bool empty() const { return count_ == 0; }
    size_t size() const { return count_; }

    void push(const T& val) {
        if (count_ == capacity_) {
            grow();
        }
        data_[(head_ + count_) % capacity_] = val;
        ++count_;
    }

    void pop() {
        if (count_ > 0) {
            head_ = (head_ + 1) % capacity_;
            --count_;
        }
    }

    T& front() { return data_[head_]; }
    const T& front() const { return data_[head_]; }

    const T& at(size_t idx) const {
        return data_[(head_ + idx) % capacity_];
    }
};

// =============================================================================
// MinHeap<T> — Hand-written binary min-heap (replaces std::priority_queue)
// Uses operator> so smaller elements have higher priority.
// =============================================================================
template <typename T>
class MinHeap {
private:
    DynArray<T> data_;

    void siftUp(size_t idx) {
        while (idx > 0) {
            const size_t parent = (idx - 1) / 2;
            if (data_[parent] > data_[idx]) {
                T tmp = std::move(data_[parent]);
                data_[parent] = std::move(data_[idx]);
                data_[idx] = std::move(tmp);
                idx = parent;
            } else {
                break;
            }
        }
    }

    void siftDown(size_t idx) {
        const size_t n = data_.size();
        while (true) {
            size_t smallest = idx;
            const size_t left = 2 * idx + 1;
            const size_t right = 2 * idx + 2;
            if (left < n && data_[smallest] > data_[left]) {
                smallest = left;
            }
            if (right < n && data_[smallest] > data_[right]) {
                smallest = right;
            }
            if (smallest != idx) {
                T tmp = std::move(data_[idx]);
                data_[idx] = std::move(data_[smallest]);
                data_[smallest] = std::move(tmp);
                idx = smallest;
            } else {
                break;
            }
        }
    }

public:
    bool empty() const { return data_.empty(); }
    size_t size() const { return data_.size(); }

    const T& top() const { return data_[0]; }

    void push(const T& val) {
        data_.push_back(val);
        siftUp(data_.size() - 1);
    }

    void pop() {
        if (data_.empty()) {
            return;
        }
        if (data_.size() == 1) {
            data_.pop_back();
            return;
        }
        data_[0] = std::move(data_.back());
        data_.pop_back();
        siftDown(0);
    }
};

// =============================================================================
// IntMap — Hand-written int -> int map (replaces std::unordered_map<int, int>)
// =============================================================================
class IntMap {
private:
    struct Entry {
        int key;
        int value;
    };
    DynArray<Entry> entries_;

public:
    bool contains(int key) const {
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].key == key) {
                return true;
            }
        }
        return false;
    }

    bool tryGet(int key, int& outValue) const {
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].key == key) {
                outValue = entries_[i].value;
                return true;
            }
        }
        return false;
    }

    void set(int key, int value) {
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].key == key) {
                entries_[i].value = value;
                return;
            }
        }
        entries_.push_back(Entry{key, value});
    }
};

} // namespace EscapeNetwork
