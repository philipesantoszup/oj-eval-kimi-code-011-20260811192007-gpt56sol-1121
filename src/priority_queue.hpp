#ifndef SJTU_PRIORITY_QUEUE_HPP
#define SJTU_PRIORITY_QUEUE_HPP

#include <cstddef>
#include <functional>
#include "exceptions.hpp"

namespace sjtu {
/**
 * @brief a container like std::priority_queue which is a heap internal.
 * **Exception Safety**: The `Compare` operation might throw exceptions for certain data.
 * In such cases, any ongoing operation should be terminated, and the priority queue should be restored to its original state before the operation began.
 */
template<typename T, class Compare = std::less<T>>
class priority_queue {
private:
	struct node {
		T value;
		node *left;
		node *right;
		size_t rank;

		explicit node(const T &value_, size_t rank_ = 1)
			: value(value_), left(nullptr), right(nullptr), rank(rank_) {}
	};

	struct clone_task {
		const node *source;
		node **destination;
		clone_task *next;

		clone_task(const node *source_, node **destination_, clone_task *next_)
			: source(source_), destination(destination_), next(next_) {}
	};

	node *root;
	size_t current_size;
	Compare *compare;

	static size_t get_rank(const node *cur) {
		return cur == nullptr ? 0 : cur->rank;
	}

	/**
	 * No links are changed until all recursive comparisons have succeeded.
	 * Thus a comparison exception leaves both input heaps unchanged.
	 */
	node *meld(node *first, node *second) {
		if (first == nullptr) return second;
		if (second == nullptr) return first;
		if ((*compare)(first->value, second->value)) {
			node *tmp = first;
			first = second;
			second = tmp;
		}

		node *new_right = meld(first->right, second);
		first->right = new_right;
		if (get_rank(first->left) < get_rank(first->right)) {
			node *tmp = first->left;
			first->left = first->right;
			first->right = tmp;
		}
		first->rank = get_rank(first->right) + 1;
		return first;
	}

	/** Delete a tree iteratively, so even a highly unbalanced tree is safe. */
	static void clear_tree(node *cur) {
		while (cur != nullptr) {
			if (cur->left != nullptr) {
				node *left = cur->left;
				cur->left = left->right;
				left->right = cur;
				cur = left;
			} else {
				node *right = cur->right;
				delete cur;
				cur = right;
			}
		}
	}

	static void clear_tasks(clone_task *task) {
		while (task != nullptr) {
			clone_task *next = task->next;
			delete task;
			task = next;
		}
	}

	/** Clone iteratively to avoid recursion on a potentially deep left spine. */
	static node *clone_tree(const node *source) {
		if (source == nullptr) return nullptr;

		node *result = nullptr;
		clone_task *tasks = new clone_task(source, &result, nullptr);
		try {
			while (tasks != nullptr) {
				clone_task *task = tasks;
				tasks = tasks->next;
				const node *source_node = task->source;
				node **destination = task->destination;
				delete task;

				node *copied = new node(source_node->value, source_node->rank);
				*destination = copied;
				if (source_node->right != nullptr) {
					tasks = new clone_task(source_node->right, &copied->right, tasks);
				}
				if (source_node->left != nullptr) {
					tasks = new clone_task(source_node->left, &copied->left, tasks);
				}
			}
		} catch (...) {
			clear_tasks(tasks);
			clear_tree(result);
			throw;
		}
		return result;
	}

	void swap(priority_queue &other) {
		node *root_tmp = root;
		root = other.root;
		other.root = root_tmp;

		size_t size_tmp = current_size;
		current_size = other.current_size;
		other.current_size = size_tmp;

		Compare *compare_tmp = compare;
		compare = other.compare;
		other.compare = compare_tmp;
	}

public:
	/**
	 * @brief default constructor
	 */
	priority_queue() : root(nullptr), current_size(0), compare(new Compare()) {}

	/**
	 * @brief copy constructor
	 * @param other the priority_queue to be copied
	 */
	priority_queue(const priority_queue &other)
		: root(nullptr), current_size(other.current_size),
		  compare(new Compare(*other.compare)) {
		try {
			root = clone_tree(other.root);
		} catch (...) {
			delete compare;
			throw;
		}
	}

	/**
	 * @brief deconstructor
	 */
	~priority_queue() {
		clear_tree(root);
		delete compare;
	}

	/**
	 * @brief Assignment operator
	 * @param other the priority_queue to be assigned from
	 * @return a reference to this priority_queue after assignment
	 */
	priority_queue &operator=(const priority_queue &other) {
		if (this == &other) return *this;
		priority_queue copied(other);
		swap(copied);
		return *this;
	}

	/**
	 * @brief get the top element of the priority queue.
	 * @return a reference of the top element.
	 * @throws container_is_empty if empty() returns true
	 */
	const T & top() const {
		if (root == nullptr) throw container_is_empty();
		return root->value;
	}

	/**
	 * @brief push new element to the priority queue.
	 * @param e the element to be pushed
	 */
	void push(const T &e) {
		node *inserted = new node(e);
		node *new_root;
		try {
			new_root = meld(root, inserted);
		} catch (...) {
			delete inserted;
			throw runtime_error();
		}
		root = new_root;
		++current_size;
	}

	/**
	 * @brief delete the top element from the priority queue.
	 * @throws container_is_empty if empty() returns true
	 */
	void pop() {
		if (root == nullptr) throw container_is_empty();
		node *old_root = root;
		node *new_root;
		try {
			new_root = meld(old_root->left, old_root->right);
		} catch (...) {
			throw runtime_error();
		}
		root = new_root;
		--current_size;
		delete old_root;
	}

	/**
	 * @brief return the number of elements in the priority queue.
	 * @return the number of elements.
	 */
	size_t size() const {
		return current_size;
	}

	/**
	 * @brief check if the container is empty.
	 * @return true if it is empty, false otherwise.
	 */
	bool empty() const {
		return current_size == 0;
	}

	/**
	 * @brief merge another priority_queue into this one.
	 * The other priority_queue will be cleared after merging.
	 * The complexity is at most O(logn).
	 * @param other the priority_queue to be merged.
	 */
	void merge(priority_queue &other) {
		if (this == &other || other.root == nullptr) return;
		node *new_root;
		try {
			new_root = meld(root, other.root);
		} catch (...) {
			throw runtime_error();
		}
		root = new_root;
		current_size += other.current_size;
		other.root = nullptr;
		other.current_size = 0;
	}
};

}

#endif
