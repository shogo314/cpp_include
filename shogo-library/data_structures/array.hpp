#pragma once
// https://github.com/shogo314/shogo-library/blob/f4a9584f3adaff8c56df4ff1f20e52ac21156559/src/data_structures/array.hpp

/**
 * @file array.hpp
 * @brief 固定長配列
 */

#include <cassert>
#include <utility>
#include <vector>

/**
 * @brief 構築時に長さを決める固定長配列
 * @tparam T 要素の型
 */
template <typename T = long long>
class Array {
    std::vector<T> data;

    static long long checked_size(long long n) {
        assert(0 <= n);
        return n;
    }

   public:
    Array() = default;
    explicit Array(long long n) : data(checked_size(n)) {}
    Array(long long n, const T& x) : data(checked_size(n), x) {}
    explicit Array(std::vector<T> v) : data(std::move(v)) {}

    Array(const Array&) = default;
    Array& operator=(const Array& other) {
        assert(size() == other.size());
        data = other.data;
        return *this;
    }

    long long size() const { return static_cast<long long>(data.size()); }
    bool empty() const { return data.empty(); }

    typename std::vector<T>::reference operator[](long long k) {
        assert(0 <= k && k < size());
        return data[k];
    }
    typename std::vector<T>::const_reference operator[](long long k) const {
        assert(0 <= k && k < size());
        return data[k];
    }

    T get(long long k) const { return (*this)[k]; }
    void set(long long k, const T& x) { (*this)[k] = x; }
    std::vector<T> to_vector() const { return data; }
};
