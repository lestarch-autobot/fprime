# Fw/DataStructures: Basic Data Structures

`Fw/DataStructures` contains a library of basic data structures.
All the definitions in this directory are in the
namespace `Fw`.

The data structures defined here use the following concepts:

* **size:** The number of elements currently stored in a data structure.

* **capacity:** The maximum number of elements stored in a data structure.

For a fixed-size array, the size and the capacity are the same.
For other data structures, the size and the capacity are not
in general the same.
For example, a map has a capacity _C_ and a size _S_ between 0 
and _C_.

The data structures in this directory are **sequential data structures**,
i.e., they do not support direct concurrent access by multiple threads.
To use these data structures in a multithreaded context, you need
to provide separate concurrency control.
The most common way to do this is to make the data
structure a member of an active or queued component and to use
the component queue to guard the access to the structure.

## 1. Arrays

An **array** _A_ stores _S_ elements for _S > 0_ at indices
0, 1, ..., _S_ - 1.
The elements are stored in **backing memory** _M_.
An array provides bounds-checked access to the array elements
stored in _M_.

`Fw/DataStructures` provides the following array templates:

|Name|Description|
|----|-----------|
|[`Array`](Array.md)|A bounds-checked array with internal memory for storing the array elements|
|[`ExternalArray`](ExternalArray.md)|A bounds-checked array with external memory for storing the array elements|

## 2. Stacks

A **stack** is a data structure that provides push and pop
operations in last-in-first-out (LIFO) order.

### 2.1. Templates

`Fw/DataStructures` provides the following stack templates:

|Name|Description|
|----|-----------|
|[`ExternalStack`](ExternalStack.md)|A stack with external memory for storing the stack items|
|[`Stack`](Stack.md)|A stack with internal memory for storing the stack items|
|[`StackBase`](StackBase.md)|The abstract base class for a stack|

### 2.2. Class Diagram

```mermaid
classDiagram
    SizedContainer <|-- StackBase
    StackBase <|-- ExternalStack
    StackBase <|-- Stack
```

`StackBase` is a derived class of [`SizedContainer`](SizedContainer.md),
which represents a generic container with a capacity and a size.

## 3. FIFO Queues

A **FIFO queue** is a data structure that
provides enqueue and dequeue operations in
first-in-first-out (FIFO) order.

### 3.1. Templates

`Fw/DataStructures` provides the following FIFO queue templates:

|Name|Description|
|----|-----------|
|[`ExternalFifoQueue`](ExternalFifoQueue.md)|A FIFO queue with external memory for storing the queue items|
|[`FifoQueue`](FifoQueue.md)|A FIFO queue with internal memory for storing the queue items|
|[`FifoQueueBase`](FifoQueueBase.md)|The abstract base class for a FIFO queue|

The queue implementations use a template called 
[`CircularIndex`](CircularIndex.md)
for representing a **circular index**, i.e., an index that wraps around modulo 
an integer.
You can use this template to represent any circular index.

### 3.2. Class Diagram

```mermaid
classDiagram
    SizedContainer <|-- FifoQueueBase
    FifoQueueBase <|-- ExternalFifoQueue
    FifoQueueBase <|-- FifoQueue
```

`FifoQueueBase` is a derived class of [`SizedContainer`](SizedContainer.md),
which represents a generic container with a capacity and a size.

## 4. Maps

A **map** is a data structure that associates keys to values.
It provides insert, remove, and find operations.

### 4.1. Templates

`Fw/DataStructures` provides the following map templates:

|Name|Description|
|----|-----------|
|[`ArrayMap`](ArrayMap.md)|An array-based map with internal memory for storing the array|
|[`ExternalArrayMap`](ExternalArrayMap.md)|An array-based map with external memory for storing the array|
|[`ExternalRedBlackTreeMap`](ExternalRedBlackTreeMap.md)|A red-black tree with external memory for storing the tree|
|[`ExternalSortedArrayMap`](ExternalSortedArrayMap.md)|A sorted-array-based map with external memory for storing the array|
|[`MapBase`](MapBase.md)|The abstract base class for a map|
|[`RedBlackTreeMap`](RedBlackTreeMap.md)|A red-black tree with internal memory for storing the tree|
|[`SortedArrayMap`](SortedArrayMap.md)|A sorted-array-based map with internal memory for storing the array|

### 4.2. Class Diagram

```mermaid
classDiagram
    SizedContainer <|-- MapBase
    MapBase <|-- ArrayMap
    MapBase <|-- ExternalArrayMap
    MapBase <|-- ExternalRedBlackTreeMap
    MapBase <|-- ExternalSortedArrayMap
    MapBase <|-- RedBlackTreeMap
    MapBase <|-- SortedArrayMap
```

`MapBase` is a derived class of [`SizedContainer`](SizedContainer.md),
which represents a generic container with a capacity and a size.

### 4.3. Choosing an Implementation

The implementations provide the same interface and differ in time cost,
memory cost, iteration order, and the requirements on the key type. In the table, _n_ is the size and _c_ is the capacity.

|Operation|Array|Sorted array|Red-black tree|
|---------|-----|------------|--------------|
|Find|_O_(_n_)|_O_(log _n_)|_O_(log _n_)|
|Insert, key present|_O_(_n_)|_O_(log _n_)|_O_(log _n_)|
|Insert, key not present|_O_(_n_)|_O_(_n_)|_O_(log _n_)|
|Remove|_O_(_n_)|_O_(_n_)|_O_(log _n_)|
|Clear|_O_(1)|_O_(1)|_O_(_c_)|
|Iterate over all entries|_O_(_n_)|_O_(_n_)|_O_(_n_)|
|Insert _c_ new keys, worst case|_O_(_c_<sup>2</sup>) comparisons|_O_(_c_<sup>2</sup>) entry copies|_O_(_c_ log _c_)|
|Iteration order|Not specified|Ascending|Ascending|
|Insert or remove during iteration|Not supported|Not supported|Not supported|
|Required of the key type|`operator==`|`operator==` and `operator<`|`operator==` and `operator<`|
|Storage per unit of capacity|One entry|One entry|One entry, three links, a color, and a free-list slot|

Notes:

* For the sorted array and the red-black tree, `operator<` must be a
  strict total order consistent with `operator==`. If it is not (for
  example, a floating-point key that can be NaN), entries can become
  unreachable. Do not use such values. `Fw::Time` is another such type
  when times with different time bases can be stored: it treats them as
  incomparable. An insert of an existing key can then add a duplicate
  entry and consume capacity. The array implementation does
  not depend on `operator<`, so there such a value cannot make other
  entries unreachable; a value that is not equal to itself (NaN) is
  still never found or removed there, and each insert of it adds a new
  entry.

* The sorted array reaches its worst case when the keys are inserted
  in descending order: filling a map of capacity _c_ then takes
  _c_(_c_ + 3) / 2 entry copies. Inserting in ascending order takes
  2 _c_ entry copies.

* Removing from a sorted array copies every entry above the removed one:
  removing the least key of _n_ takes _n_ - 1 entry copies, and removing
  the greatest key takes none. Emptying a map of capacity _c_ in ascending
  order takes _c_(_c_ - 1) / 2 entry copies; in descending order it takes
  none. If entries are consumed from one end, order the keys so that
  end is the greatest, or use a red-black tree.

* The red-black tree iterates in ascending order because its iterator
  performs an in-order traversal. See
  [`RedBlackTreeSetOrMapImpl`](RedBlackTreeSetOrMapImpl.md).

* Do not insert into or remove from a map while iterating over it.
  A sorted array shifts its entries, so the iterator can visit an entry
  twice or skip an entry. An array moves its last entry into the slot
  of a removed entry, so the iterator can skip an entry. After a
  removal or a clear, an iterator of either array may be out of range,
  and dereferencing it then fails an assertion. A red-black tree
  iterator holds a node index: after a removal or a clear it can refer
  to a freed or reused node, so dereferencing it can return a stale
  entry without failing an assertion.

* The const iterator of a map holds one iterator per implementation, so
  code that iterates over a map also instantiates the iterators of the
  other implementations for its key and value types. This costs program
  memory (tens to hundreds of bytes per instantiation on a 64-bit
  host), not RAM.

## 5. Sets

A **set** is a data structure that contains elements.
It provides insert, remove, and find operations.

### 5.1. Templates

|Name|Description|
|----|-----------|
|[`ArraySet`](ArraySet.md)|An array-based set with internal memory for storing the array|
|[`ExternalArraySet`](ExternalArraySet.md)|An array-based set with external memory for storing the array|
|[`ExternalRedBlackTreeSet`](ExternalRedBlackTreeSet.md)|A red-black tree with external memory for storing the tree|
|[`ExternalSortedArraySet`](ExternalSortedArraySet.md)|A sorted-array-based set with external memory for storing the array|
|[`RedBlackTreeSet`](RedBlackTreeSet.md)|A red-black tree with internal memory for storing the tree|
|[`SetBase`](SetBase.md)|The abstract base class for a set|
|[`SortedArraySet`](SortedArraySet.md)|A sorted-array-based set with internal memory for storing the array|

### 5.2. Class Diagram

```mermaid
classDiagram
    SizedContainer <|-- SetBase
    SetBase <|-- ArraySet
    SetBase <|-- ExternalArraySet
    SetBase <|-- ExternalRedBlackTreeSet
    SetBase <|-- ExternalSortedArraySet
    SetBase <|-- RedBlackTreeSet
    SetBase <|-- SortedArraySet
```

`SetBase` is a derived class of [`SizedContainer`](SizedContainer.md),
which represents a generic container with a capacity and a size.

### 5.3. Choosing an Implementation

The implementations provide the same interface and differ in time cost,
memory cost, iteration order, and the requirements on the element type. In the table, _n_ is the size and _c_ is the capacity.

|Operation|Array|Sorted array|Red-black tree|
|---------|-----|------------|--------------|
|Find|_O_(_n_)|_O_(log _n_)|_O_(log _n_)|
|Insert, element present|_O_(_n_)|_O_(log _n_)|_O_(log _n_)|
|Insert, element not present|_O_(_n_)|_O_(_n_)|_O_(log _n_)|
|Remove|_O_(_n_)|_O_(_n_)|_O_(log _n_)|
|Clear|_O_(1)|_O_(1)|_O_(_c_)|
|Iterate over all entries|_O_(_n_)|_O_(_n_)|_O_(_n_)|
|Insert _c_ new elements, worst case|_O_(_c_<sup>2</sup>) comparisons|_O_(_c_<sup>2</sup>) entry copies|_O_(_c_ log _c_)|
|Iteration order|Not specified|Ascending|Ascending|
|Insert or remove during iteration|Not supported|Not supported|Not supported|
|Required of the element type|`operator==`|`operator==` and `operator<`|`operator==` and `operator<`|
|Storage per unit of capacity|One entry|One entry|One entry, three links, a color, and a free-list slot|

Notes:

* For the sorted array and the red-black tree, `operator<` must be a
  strict total order consistent with `operator==`. If it is not (for
  example, a floating-point element that can be NaN), entries can become
  unreachable. Do not use such values. `Fw::Time` is another such type
  when times with different time bases can be stored: it treats them as
  incomparable. An insert of an existing element can then add a duplicate
  entry and consume capacity. The array implementation does
  not depend on `operator<`, so there such a value cannot make other
  entries unreachable; a value that is not equal to itself (NaN) is
  still never found or removed there, and each insert of it adds a new
  entry.

* The sorted array reaches its worst case when the elements are inserted
  in descending order: filling a set of capacity _c_ then takes
  _c_(_c_ + 3) / 2 entry copies. Inserting in ascending order takes
  2 _c_ entry copies.

* Removing from a sorted array copies every entry above the removed one:
  removing the least element of _n_ takes _n_ - 1 entry copies, and removing
  the greatest element takes none. Emptying a set of capacity _c_ in ascending
  order takes _c_(_c_ - 1) / 2 entry copies; in descending order it takes
  none. If entries are consumed from one end, order the elements so that
  end is the greatest, or use a red-black tree.

* The red-black tree iterates in ascending order because its iterator
  performs an in-order traversal. See
  [`RedBlackTreeSetOrMapImpl`](RedBlackTreeSetOrMapImpl.md).

* Do not insert into or remove from a set while iterating over it.
  A sorted array shifts its entries, so the iterator can visit an entry
  twice or skip an entry. An array moves its last entry into the slot
  of a removed entry, so the iterator can skip an entry. After a
  removal or a clear, an iterator of either array may be out of range,
  and dereferencing it then fails an assertion. A red-black tree
  iterator holds a node index: after a removal or a clear it can refer
  to a freed or reused node, so dereferencing it can return a stale
  entry without failing an assertion.

* The const iterator of a set holds one iterator per implementation, so
  code that iterates over a set also instantiates the iterators of the
  other implementations for its element type. This costs program
  memory (tens to hundreds of bytes per instantiation on a 64-bit
  host), not RAM.
