#ifndef VECTOR_H
#define VECTOR_H

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <utility>

using namespace std;

template <typename T>
class Vector {
public:
    Vector() = default;

    explicit Vector(size_t initialSize, const T& defaultValue = T()) : Vector() {
        allocate(initialSize);
        while (size_ < initialSize) constructBack(defaultValue);
    }

    Vector(initializer_list<T> list) : Vector() {
        allocate(list.size());
        for (const auto& item : list) constructBack(item);
    }

    Vector(const Vector& other) : Vector() {
        allocate(other.size_);
        for (const auto& item : other) constructBack(item);
    }

    Vector(Vector&& other) noexcept {
        data_ = other.data_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    ~Vector() {
        clear();
    }

    Vector& operator=(const Vector& other) {
        if (this != &other) {
            *this = Vector(other);
        }
        return *this;
    }

    Vector& operator=(Vector&& other) noexcept {
        if (this != &other) {
            clear();
            data_ = other.data_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.capacity_ = 0;
        }
        return *this;
    }

    void push_back(const T& value) { append(value); }

    void push_back(T&& value) { append(move(value)); }

    void pop_back() noexcept {
        if (!empty()) std::destroy_at(data_ + --size_);
    }

    void erase(size_t index) {
        if (index >= size_) {
            throw out_of_range("Vector index out of range");
        }
        for (size_t i = index; i + 1 < size_; ++i) {
            data_[i] = move(data_[i + 1]);
        }
        pop_back();
    }

    T* erase(T* it) {
        if (empty() || !it || it < begin() || it >= end()) {
            throw out_of_range("Vector iterator out of range");
        }
        size_t index = it - begin();
        erase(index);
        return begin() + index;
    }

    T& operator[](size_t index) {
        if (index >= size_) {
            throw out_of_range("Vector index out of range");
        }
        return data_[index];
    }

    const T& operator[](size_t index) const {
        if (index >= size_) {
            throw out_of_range("Vector index out of range");
        }
        return data_[index];
    }

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() noexcept {
        if (!data_) return;
        std::destroy_n(data_, size_);
        storage_.deallocate(data_, capacity_);
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }

    T* begin() { return data_; }
    T* end() { return size_ ? data_ + size_ : data_; }
    const T* begin() const { return data_; }
    const T* end() const { return size_ ? data_ + size_ : data_; }

private:
    // Chỉ [0, size_) chứa đối tượng đang sống. Phần dung lượng dư là bộ nhớ chưa khởi tạo.
    using Storage = std::allocator<T>;
    using Traits = std::allocator_traits<Storage>;
    Storage storage_;

    void allocate(size_t capacity) {
        if (!capacity) return;
        data_ = storage_.allocate(capacity);
        capacity_ = capacity;
    }

    template <typename U>
    void constructBack(U&& value) {
        Traits::construct(storage_, data_ + size_, std::forward<U>(value));
        ++size_;
    }

    template <typename U>
    void append(U&& value) {
        if (size_ < capacity_) {
            constructBack(std::forward<U>(value));
            return;
        }
        if (capacity_ > Traits::max_size(storage_) / 2)
            throw length_error("Vector capacity exceeded");
        Vector larger;
        larger.allocate(capacity_ ? capacity_ * 2 : 4);
        // value có thể là v[i]. Phải giữ giá trị trước khi chuyển các phần tử sang vùng mới.
        T saved(std::forward<U>(value));
        for (auto& item : *this) larger.constructBack(std::move_if_noexcept(item));
        larger.constructBack(std::move_if_noexcept(saved));
        *this = move(larger);
    }

    T* data_ = nullptr;
    size_t size_ = 0;
    size_t capacity_ = 0;
};

#endif
