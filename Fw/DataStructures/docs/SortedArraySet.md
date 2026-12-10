# SortedArraySet

`SortedArraySet` is a `final` class template
defined in [`Fw/DataStructures`](sdd.md).
It represents a sorted-array-based set with internal storage.

The set stores its elements in ascending order.
Lookup takes _O_(log _n_) time, where _n_ is the size of the set.
Insertion of a new element and removal take _O_(_n_) time.
Iteration visits the elements in ascending order.
`T` must provide `operator==` and `operator<`, and `operator<` must be
a strict total order consistent with `operator==`.

**WARNING:** If `operator<` is not a strict total order (for example,
`T` is a floating-point type and an element is NaN), then entries can
become unreachable by `find` and `remove`, and no assertion fails.
Do not use such elements.
`Fw::Time` is another such type when times with different time bases
can be stored: it treats them as incomparable. An insert of an
existing element can then add a duplicate entry and consume capacity.
[`ArraySet`](ArraySet.md) does not depend on `operator<`, so there such an element
cannot make other entries unreachable; an element that is not equal to
itself (NaN) is still never found or removed there, and each insert of
it adds a new entry.

See [Choosing an Implementation](sdd.md#53-choosing-an-implementation).

Do not insert into or remove from the set while iterating over it:
the iterator may then visit an entry twice or skip an entry, and after
a removal or a clear it may be out of range, so that dereferencing it
fails an assertion.

See [`SortedArraySetOrMapImpl`](SortedArraySetOrMapImpl.md) for details.

## 1. Template Parameters

`SortedArraySet` has the following template parameters.

|Kind|Name|Purpose|
|----|----|-------|
|`typename`|`T`|The type of an element in the set|
|`FwSizeType`|`C`|The capacity, i.e., the maximum number of elements that the set can store|

`SortedArraySet` statically asserts that `C > 0`.

## 2. Base Class

`SortedArraySet` is publicly derived from
[`SetBase<T>`](SetBase.md).

<a name="Public-Types"></a>
## 3. Public Types

`SortedArraySet` defines the following public types:

|Name|Definition|
|----|----------|
|`ConstIterator`|Alias of [`SetConstIterator<T>`](SetConstIterator.md)|
|`Entry`|Alias of [`SetOrMapImplEntry<T, Nil>`](SetOrMapImplEntry.md)|
|`Entries`|Alias of `Entry[C]`|

The type `Nil` is defined [in this file](Nil.md).

## 4. Private Member Variables

`SortedArraySet` has the following private member variables.

|Name|Type|Purpose|Default Value|
|----|----|-------|-------------|
|`m_extSet`|[`ExternalSortedArraySet<T>`](ExternalSortedArraySet.md)|The external set implementation|C++ default initialization|
|`m_entries`|`Entries`|The array providing the backing memory for `m_extSet`|C++ default initialization|

The type `Entry` is defined [in this section](SortedArraySet.md#Public-Types).

```mermaid
classDiagram
    SortedArraySet *-- ExternalSortedArraySet
```

## 5. Public Constructors and Destructors

### 5.1. Zero-Argument Constructor

```c++
SortedArraySet()
```

Initialize `m_extSet` with `ExternalSortedArraySet<T>(m_entries, C)`.

_Example:_
```c++
SortedArraySet<U32, 10> set;
```

### 5.2. Copy Constructor

```c++
SortedArraySet(const SortedArraySet<T, C>& set)
```

1. Initialize `m_extSet` with `ExternalSortedArraySet<T>(m_entries, C)`.

2. Set `*this = set`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set s1;
// Insert an item
const U32 element = 42;
const auto status = s1.insert(element);
ASSERT_EQ(status, Success::SUCCESS);
// Call the copy constructor
Set s2(s1);
ASSERT_EQ(s2.getSize(), 1);
```

### 5.3. Destructor

```c++
~SortedArraySet() override
```

Defined as `= default`.

## 6. Public Member Functions

### 6.1. operator=

```c++
SortedArraySet<T, C>& operator=(const SortedArraySet<T, C>& set)
```

1. If `&set != this`

    1. Call `m_extSet.copyDataFrom(set)`.

1. Return `*this`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set s1;
// Insert an item
U32 element = 42;
auto status = s1.insert(element);
ASSERT_EQ(status, Success::SUCCESS);
// Call the default constructor
Set s2;
ASSERT_EQ(s2.getSize(), 0);
// Call the copy assignment operator
s2 = s1;
ASSERT_EQ(s2.getSize(), 1);
status = s2.find(element);
ASSERT_EQ(status, Success::SUCCESS);
```

### 6.2. begin

```c++
ConstIterator begin() const override
```

Return `m_extSet.begin()`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
// Insert an element in the set
const auto status = set.insert(42);
ASSERT_EQ(status, Fw::Success::SUCCESS);
// Get a set const iterator object
auto it = set.begin();
// Use the iterator to access the element
ASSERT_EQ(*it, 42);
```

### 6.3. clear

```c++
void clear() override
```

Call `m_extSet.clear()`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
const auto status = set.insert(42);
ASSERT_EQ(set.getSize(), 1);
set.clear();
ASSERT_EQ(set.getSize(), 0);
```

### 6.4. end

```c++
ConstIterator end() const override
```

Return `m_extSet.end()`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
// Call the zero-argument constructor
Set set;
// Insert an element in the set
auto status = set.insert(42);
ASSERT_EQ(status, Fw::Success::SUCCESS);
// Get a set const iterator object
auto iter = set.begin();
// Check that iter is not at the end
ASSERT_NE(iter, set.end());
// Increment iter
iter++;
// Check that iter is at the end
ASSERT_EQ(iter, set.end());
```

### 6.5. find

```c++
Success find(const T& element) const override
```

Return `m_extSet.find(element)`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
auto status = set.find(42);
ASSERT_EQ(status, Success::FAILURE);
status = set.insert(42);
ASSERT_EQ(status, Success::SUCCESS);
status = set.find(42);
ASSERT_EQ(status, Success::SUCCESS);
```

### 6.6. getCapacity

```c++
FwSizeType getCapacity() const override
```

Return `m_extSet.getCapacity()`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
ASSERT_EQ(set.getCapacity(), 10);
```

### 6.7. getSize

```c++
FwSizeType getSize() const override
```

Return `m_extSet.getSize()`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
auto size = set.getSize();
ASSERT_EQ(size, 0);
const auto status = set.insert(42);
ASSERT_EQ(status, Success::SUCCESS);
size = set.getSize();
ASSERT_EQ(size, 1);
```

### 6.8. insert

```c++
Success insert(const T& element) override
```

Return `m_extSet.insert(element)`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
auto size = set.getSize();
ASSERT_EQ(size, 0);
const auto status = set.insert(42);
ASSERT_EQ(status, Success::SUCCESS);
size = set.getSize();
ASSERT_EQ(size, 1);
```

### 6.9. remove

```c++
Success remove(const T& element) override
```

Return `m_extSet.remove(element)`.

_Example:_
```c++
using Set = SortedArraySet<U32, 10>;
Set set;
auto size = set.getSize();
ASSERT_EQ(size, 0);
auto status = set.insert(42);
ASSERT_EQ(status, Success::SUCCESS);
size = set.getSize();
ASSERT_EQ(size, 1);
// Element does not exist
status = set.remove(0);
ASSERT_EQ(status, Success::FAILURE);
ASSERT_EQ(set.getSize(), 1);
// Element exists
status = set.remove(42);
ASSERT_EQ(status, Success::SUCCESS);
ASSERT_EQ(set.getSize(), 0);
```
