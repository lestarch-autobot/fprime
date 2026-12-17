# SetConstIterator

`SetConstIterator` is a class for performing immutable iteration over a set.
The iteration order depends on the set implementation.
See [Choosing an Implementation](sdd.md#53-choosing-an-implementation).

## 1. Template Parameters

`SetConstIterator` has the following template parameters:

|Kind|Name|Purpose|
|----|----|-------|
|`typename`|`T`|The type of an element in the set|

## 2. Public Types

`SetConstIterator` defines the following public types:

|Name|Definition|
|----|----------|
|`ArrayIterator`|Alias of [`ArraySetOrMapImpl<T, Nil>::ConstIterator`](ArraySetOrMapImpl.md)|
|`RedBlackTreeIterator`|Alias of [`RedBlackTreeSetOrMapImpl<T, Nil>::ConstIterator`](RedBlackTreeSetOrMapImpl.md)|
|`SortedArrayIterator`|Alias of [`SortedArraySetOrMapImpl<T, Nil>::ConstIterator`](SortedArraySetOrMapImpl.md)|

The type `Nil` is defined [in this file](Nil.md).

## 3. Constructors and Destructors

`SetConstIterator` provides the following constructors and destructors:

1. One constructor for each set implementation.
   The set implementations use these constructors to provide iterators.

1. A copy constructor.

1. A destructor.

## 4. Public Member Functions

`SetConstIterator` provides the following member functions.

### 4.1. operator=

Defined as `= default`.

### 4.2. operator==

```c++
bool operator==(const SetConstIterator& it) const
```

Compare two `SetConstIterator` instances for equality.

1. If the implementations differ, then return `false`.

1. Otherwise check whether the implementations have equal values.

### 4.3. operator !=

```c++
bool operator!=(const SetConstIterator& it) const
```

Return the negation of `operator==`.

### 4.4. operator++

```c++
SetConstIterator& operator++()
SetConstIterator operator++(int)
```

Increment the iterator.

### 4.5. isInRange()

```c++
bool isInRange() const
```

Check whether the iterator is in range.
It is a runtime error to attempt to access a set element through an iterator
for which `isInRange` evaluates to `false`.
In this case an assertion failure will occur.

### 4.6. operator*

```c++
const EntryBase& operator*() const
```

Return a `const` reference to the `T` element
pointed to by the iterator.
If the iterator is not in range for the map, an assertion failure will occur.
It is not recommended to use this operation
after updating the set that the iterator points to.

### 4.7. operator->

```c++
const EntryBase* operator->() const
```

Return a pointer to the `const T` element
pointed to by the iterator.
If the iterator is not in range for the map, an assertion failure will occur.
It is not recommended to use this operation
after updating the set that the iterator points to.
