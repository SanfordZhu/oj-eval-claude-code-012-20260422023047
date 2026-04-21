/**
 * implement a container like std::linked_hashmap
 */
#ifndef SJTU_LINKEDHASHMAP_HPP
#define SJTU_LINKEDHASHMAP_HPP

// only for std::equal_to<T> and std::hash<T>
#include <functional>
#include <cstddef>
#include "utility.hpp"
#include "exceptions.hpp"

namespace sjtu {
    /**
     * In linked_hashmap, iteration ordering is differ from map,
     * which is the order in which keys were inserted into the map.
     * You should maintain a doubly-linked list running through all
     * of its entries to keep the correct iteration order.
     *
     * Note that insertion order is not affected if a key is re-inserted
     * into the map.
     */

template<
	class Key,
	class T,
	class Hash = std::hash<Key>,
	class Equal = std::equal_to<Key>
> class linked_hashmap {
private:
    struct Node {
        typename linked_hashmap::value_type data;
        Node *prev, *next;       // doubly linked list (insertion order)
        Node *hash_next;         // bucket chain
        Node(const typename linked_hashmap::value_type &v)
            : data(v), prev(nullptr), next(nullptr), hash_next(nullptr) {}
    };

    Node **buckets = nullptr;
    size_t capacity = 0;
    size_t count_ = 0;
    Node *head = nullptr;
    Node *tail = nullptr;

    static constexpr double LOAD_FACTOR = 0.75;
    static constexpr size_t INITIAL_CAP = 16;

    Hash hasher;
    Equal equals;

    size_t index_for(const Key &k, size_t cap) const {
        return hasher(k) % cap;
    }

    void init_buckets(size_t cap) {
        capacity = cap;
        buckets = new Node*[capacity];
        for (size_t i = 0; i < capacity; ++i) buckets[i] = nullptr;
    }

    void attach_list(Node *n) {
        if (!tail) {
            head = tail = n;
        } else {
            tail->next = n;
            n->prev = tail;
            tail = n;
        }
    }

    void attach_bucket(Node *n) {
        size_t idx = index_for(n->data.first, capacity);
        n->hash_next = buckets[idx];
        buckets[idx] = n;
    }

    void detach_list(Node *n) {
        if (n->prev) n->prev->next = n->next; else head = n->next;
        if (n->next) n->next->prev = n->prev; else tail = n->prev;
        n->prev = n->next = nullptr;
    }

    void detach_bucket(Node *n) {
        size_t idx = index_for(n->data.first, capacity);
        Node *cur = buckets[idx], *pre = nullptr;
        while (cur) {
            if (cur == n) {
                if (pre) pre->hash_next = cur->hash_next; else buckets[idx] = cur->hash_next;
                cur->hash_next = nullptr;
                return;
            }
            pre = cur; cur = cur->hash_next;
        }
    }

    void rehash(size_t new_cap) {
        Node **old = buckets; size_t old_cap = capacity;
        init_buckets(new_cap);
        // reattach all nodes to new buckets using list order
        for (Node *cur = head; cur; cur = cur->next) {
            cur->hash_next = nullptr;
            attach_bucket(cur);
        }
        if (old) delete [] old;
    }

    void ensure_capacity() {
        if (capacity == 0) init_buckets(INITIAL_CAP);
        if (count_ + 1 > static_cast<size_t>(capacity * LOAD_FACTOR)) {
            rehash(capacity * 2);
        }
    }

    Node* find_node(const Key &key) const {
        if (capacity == 0) return nullptr;
        size_t idx = index_for(key, capacity);
        Node *cur = buckets[idx];
        while (cur) {
            if (equals(cur->data.first, key)) return cur;
            cur = cur->hash_next;
        }
        return nullptr;
    }

    void clear_all() {
        Node *cur = head;
        while (cur) {
            Node *nxt = cur->next;
            delete cur;
            cur = nxt;
        }
        head = tail = nullptr;
        count_ = 0;
        if (buckets) {
            delete [] buckets;
            buckets = nullptr;
        }
        capacity = 0;
    }

public:
	/**
	 * the internal type of data.
	 * it should have a default constructor, a copy constructor.
	 * You can use sjtu::linked_hashmap as value_type by typedef.
	 */
	typedef pair<const Key, T> value_type;

	/**
	 * see BidirectionalIterator at CppReference for help.
	 *
	 * if there is anything wrong throw invalid_iterator.
	 *     like it = linked_hashmap.begin(); --it;
	 *       or it = linked_hashmap.end(); ++end();
	 */
	class const_iterator;
	class iterator {
	private:
		linked_hashmap *owner = nullptr;
        Node *node = nullptr;

        // define our own tag to avoid including <iterator>
        struct bidirectional_iterator_tag {};
	public:
		using difference_type = std::ptrdiff_t;
		using value_type = typename linked_hashmap::value_type;
		using pointer = value_type*;
		using reference = value_type&;
		using iterator_category = bidirectional_iterator_tag;

		iterator() {}
		iterator(const iterator &other) : owner(other.owner), node(other.node) {}
        iterator(linked_hashmap *o, Node *n) : owner(o), node(n) {}
		/**
		 * iter++
		 */
		iterator operator++(int) {
            if (!owner || node == nullptr) throw invalid_iterator();
            iterator tmp(*this);
            node = node->next;
            return tmp;
        }
		/**
		 * ++iter
		 */
		iterator & operator++() {
            if (!owner || node == nullptr) throw invalid_iterator();
            node = node->next;
            return *this;
        }
		/**
		 * iter--
		 */
		iterator operator--(int) {
            if (!owner) throw invalid_iterator();
            if (node == nullptr) throw invalid_iterator();
            iterator tmp(*this);
            if (!node->prev) throw invalid_iterator();
            node = node->prev;
            return tmp;
        }
		/**
		 * --iter
		 */
		iterator & operator--() {
            if (!owner) throw invalid_iterator();
            if (node == nullptr) {
                if (!owner->tail) throw invalid_iterator();
                node = owner->tail;
                return *this;
            }
            if (!node->prev) throw invalid_iterator();
            node = node->prev;
            return *this;
        }
		/**
		 * dereference
		 */
		value_type & operator*() const {
            if (!owner || node == nullptr) throw invalid_iterator();
            return node->data;
        }
		bool operator==(const iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
		bool operator==(const const_iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
		/**
		 * inequality
		 */
		bool operator!=(const iterator &rhs) const { return !(*this == rhs); }
		bool operator!=(const const_iterator &rhs) const { return !(*this == rhs); }

		/**
		 * for the support of it->first.
		 */
		value_type* operator->() const noexcept { return node ? &node->data : nullptr; }

        friend class linked_hashmap;
        friend class const_iterator;
	};

	class const_iterator {
		// similar to iterator
	private:
		const linked_hashmap *owner = nullptr;
        Node *node = nullptr;
        struct bidirectional_iterator_tag {};
	public:
		using difference_type = std::ptrdiff_t;
		using value_type = typename linked_hashmap::value_type;
		using pointer = const value_type*;
		using reference = const value_type&;
		using iterator_category = bidirectional_iterator_tag;
		const_iterator() {}
		const_iterator(const const_iterator &other) : owner(other.owner), node(other.node) {}
		const_iterator(const iterator &other) : owner(other.owner), node(other.node) {}
        const_iterator(const linked_hashmap *o, Node *n) : owner(o), node(n) {}
		// postfix ++
        const_iterator operator++(int) {
            if (!owner || node == nullptr) throw invalid_iterator();
            const_iterator tmp(*this);
            node = node->next;
            return tmp;
        }
        // prefix ++
        const_iterator &operator++() {
            if (!owner || node == nullptr) throw invalid_iterator();
            node = node->next;
            return *this;
        }
        // postfix --
        const_iterator operator--(int) {
            if (!owner) throw invalid_iterator();
            if (node == nullptr) throw invalid_iterator();
            const_iterator tmp(*this);
            if (!node->prev) throw invalid_iterator();
            node = node->prev;
            return tmp;
        }
        // prefix --
        const_iterator &operator--() {
            if (!owner) throw invalid_iterator();
            if (node == nullptr) {
                if (!owner->tail) throw invalid_iterator();
                node = owner->tail;
                return *this;
            }
            if (!node->prev) throw invalid_iterator();
            node = node->prev;
            return *this;
        }
        reference operator*() const {
            if (!owner || node == nullptr) throw invalid_iterator();
            return node->data;
        }
        bool operator==(const const_iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
        bool operator==(const iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
        bool operator!=(const const_iterator &rhs) const { return !(*this == rhs); }
        bool operator!=(const iterator &rhs) const { return !(*this == rhs); }
        pointer operator->() const noexcept { return node ? &node->data : nullptr; }

        friend class linked_hashmap;
    };


	/**
	 * two constructors
	 */
	linked_hashmap() { init_buckets(INITIAL_CAP); }
	linked_hashmap(const linked_hashmap &other) : hasher(other.hasher), equals(other.equals) {
        init_buckets(other.capacity ? other.capacity : INITIAL_CAP);
        for (Node *cur = other.head; cur; cur = cur->next) {
            insert(cur->data);
        }
    }

	/**
	 * assignment operator
	 */
	linked_hashmap & operator=(const linked_hashmap &other) {
        if (this == &other) return *this;
        clear_all();
        hasher = other.hasher;
        equals = other.equals;
        init_buckets(other.capacity ? other.capacity : INITIAL_CAP);
        for (Node *cur = other.head; cur; cur = cur->next) {
            insert(cur->data);
        }
        return *this;
    }

	/**
	 * Destructors
	 */
	~linked_hashmap() { clear_all(); }

	/**
	 * access specified element with bounds checking
	 */
	T & at(const Key &key) {
        Node *n = find_node(key);
        if (!n) throw index_out_of_bound();
        return n->data.second;
    }
	const T & at(const Key &key) const {
        Node *n = find_node(key);
        if (!n) throw index_out_of_bound();
        return n->data.second;
    }

	/**
	 * access specified element (inserting if absent)
	 */
	T & operator[](const Key &key) {
        Node *n = find_node(key);
        if (n) return n->data.second;
        ensure_capacity();
        value_type v(key, T());
        Node *nn = new Node(v);
        attach_list(nn);
        attach_bucket(nn);
        ++count_;
        return nn->data.second;
    }

	/**
	 * behave like at() in const context
	 */
	const T & operator[](const Key &key) const {
        Node *n = find_node(key);
        if (!n) throw index_out_of_bound();
        return n->data.second;
    }

	/**
	 * return iterator to the beginning
	 */
	iterator begin() { return iterator(this, head); }
	const_iterator cbegin() const { return const_iterator(this, head); }

	/**
	 * return iterator to past-the-end
	 */
	iterator end() { return iterator(this, nullptr); }
	const_iterator cend() const { return const_iterator(this, nullptr); }

	/**
	 * checks whether the container is empty
	 */
	bool empty() const { return count_ == 0; }

	/**
	 * returns the number of elements.
	 */
	size_t size() const { return count_; }

	/**
	 * clears the contents
	 */
	void clear() { clear_all(); init_buckets(INITIAL_CAP); }

	/**
	 * insert an element.
	 */
	pair<iterator, bool> insert(const value_type &value) {
        Node *exists = find_node(value.first);
        if (exists) {
            return pair<iterator, bool>(iterator(this, exists), false);
        }
        ensure_capacity();
        Node *nn = new Node(value);
        attach_list(nn);
        attach_bucket(nn);
        ++count_;
        return pair<iterator, bool>(iterator(this, nn), true);
    }

	/**
	 * erase the element at pos.
	 */
	void erase(iterator pos) {
        if (pos.owner != this || pos.node == nullptr) throw invalid_iterator();
        Node *n = pos.node;
        detach_list(n);
        detach_bucket(n);
        delete n;
        --count_;
    }

	/**
	 * Returns the number of elements with key (0 or 1).
	 */
	size_t count(const Key &key) const { return find_node(key) ? 1 : 0; }

	/**
	 * Finds an element with key equivalent to key.
	 */
	iterator find(const Key &key) {
        Node *n = find_node(key);
        return iterator(this, n);
    }
	const_iterator find(const Key &key) const {
        Node *n = find_node(key);
        return const_iterator(this, n);
    }
};

}

#endif
