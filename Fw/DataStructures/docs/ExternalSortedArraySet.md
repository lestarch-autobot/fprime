# ExternalSortedArraySet

`ExternalSortedArraySet` is a `final` class template
defined in [`Fw/DataStructures`](sdd.md).
It represents a sorted-array-based set with external storage.
Internally it maintains a [`SortedArraySetOrMapImpl`](SortedArraySetOrMapImpl.md)
as the set implementation.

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
[`ExternalArraySet`](ExternalArraySet.md) does not depend on `operator<`, so there such an element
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

`ExternalSortedArraySet` has the following template parameters.

|Kind|Name|Purpose|
|----|----|-------|
|`typename`|`T`|The type of an element in the set|

## 2. Base Class

`ExternalSortedArraySet` is publicly derived from
[`SetBase<T>`](SetBase.md).

<a name="Public-Types"></a>
## 3. Public Types

`ExternalSortedArraySet` defines the following public types:

|Name|Definition|
|----|----------|
|`ConstIterator`|Alias of [`SetConstIterator<T>`](SetConstIterator.md)|
|`Entry`|Alias of [`SetOrMapImplEntry<T, Nil>`](SetOrMapImplEntry.md)|

The type `Nil` is defined [in this file](Nil.md).

## 4. Private Member Variables

`ExternalSortedArraySet` has the following private member variables.

|Name|Type|Purpose|Default Value|
|----|----|-------|-------------|
|`m_impl`|[`SortedArraySetOrMapImpl<T, Nil>`](SortedArraySetOrMapImpl.md)|The set implementation|C++ default initialization|

The type `Nil` is defined [in this file](Nil.md).

```mermaid
classDiagram
    ExternalSortedArraySet *-- SortedArraySetOrMapImpl
```

## 5. Public Constructors and Destructors

### 5.1. Zero-Argument Constructor

```c++
ExternalSortedArraySet()
```

Initialize each member variable with its default value.

_Example:_
```c++
ExternalSortedArraySet<U32> set;
```

### 5.2. Constructor Providing Typed Backing Storage

```c++
ExternalSortedArraySet(Entry* entries, FwSizeType capacity)
```

`entries` must point to a primitive array of at least `capacity`
elements of type `Entry`.
The type `Entry` is defined [in this section](ExternalSortedArraySet.md#Public-Types).

Call `setStorage(entries, capacity)`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
```

### 5.3. Constructor Providing Untyped Backing Storage

```c++
ExternalSortedArraySet(ByteArray data, FwSizeType capacity)
```

`data` must be aligned according to 
[`getByteArrayAlignment()`](#getByteArrayAlignment) and must
contain at least [`getByteArraySize(capacity)`](#getByteArraySize) bytes.

Call `setStorage(data, capacity)`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
constexpr U8 alignment = Set::getByteArrayAlignment();
constexpr FwSizeType byteArraySize = Set::getByteArraySize(capacity);
alignas(alignment) U8 bytes[byteArraySize];
ExternalSortedArraySet<U32> set(ByteArray(&bytes[0], sizeof bytes), capacity);
```

### 5.4. Copy Constructor

```c++
ExternalSortedArraySet(const ExternalSortedArraySet<T>& set)
```

Set `*this = set`.

**WARNING:** The copy shares the backing storage of the original and
has its own size. It is not a snapshot. After either object is modified,
do not use the other one: its entries have been shifted or overwritten, so
its size is stale, it can hold duplicate or missing entries, `find` and
`remove` can miss stored entries, and no assertion fails.
The copy does not own the storage. If the original was given untyped
(`ByteArray`) storage, it destroys the entries when it is destroyed or
given other storage; do not use the copy after that.
Use `copyDataFrom` to copy the entries into separate storage.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 3;
Set::Entry entries[capacity];
// Call the constructor providing backing storage
Set m1(entries, capacity);
// Insert an item
const auto status = m1.insert(42);
ASSERT_EQ(status, Success::SUCCESS);
// Call the copy constructor
Set m2(m1);
ASSERT_EQ(m2.getSize(), 1);
```

### 5.5. Destructor

```c++
~ExternalSortedArraySet() override
```

Defined as `= default`.

## 6. Public Member Functions

### 6.1. operator=

```c++
ExternalSortedArraySet<T>& operator=(const ExternalSortedArraySet<T>& set)
```

1. If `&set != this`

    1. Set `m_impl = set.m_impl`.

1. Return `*this`.

**WARNING:** The copy shares the backing storage of the original and
has its own size. It is not a snapshot. After either object is modified,
do not use the other one: its entries have been shifted or overwritten, so
its size is stale, it can hold duplicate or missing entries, `find` and
`remove` can miss stored entries, and no assertion fails.
The copy does not own the storage. If the original was given untyped
(`ByteArray`) storage, it destroys the entries when it is destroyed or
given other storage; do not use the copy after that.
Use `copyDataFrom` to copy the entries into separate storage.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 3;
Set::Entry entries[capacity];
// Call the constructor providing backing storage
Set m1(entries, capacity);
// Insert an item
const auto status = m1.insert(42);
ASSERT_EQ(status, Success::SUCCESS);
// Call the default constructor
Set m2;
ASSERT_EQ(m2.getSize(), 0);
// Call the copy assignment operator
m2 = m1;
ASSERT_EQ(m2.getSize(), 1);
```

### 6.2. begin

```c++
ConstIterator begin() const override
```

Return `ConstIterator(m_impl.begin())`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
// Call the constructor providing backing storage
Set set(entries, capacity);
// Insert an entry in the set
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

Call `m_impl.clear()`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
const auto status = set.insert(42);
ASSERT_EQ(set.getSize(), 1);
set.clear();
ASSERT_EQ(set.getSize(), 0);
```

### 6.4. end

```c++
ConstIterator end() const override
```

Return `ConstIterator(m_impl.end())`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
// Call the constructor providing backing storage
Set set(entries, capacity);
// Insert an entry in the set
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

1. Set `Nil nil = {}`.

1. Return `m_impl.find(element, nil)`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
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

Return `m_impl.getCapacity()`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
ASSERT_EQ(set.getCapacity(), capacity);
```

### 6.7. getSize

```c++
FwSizeType getSize() const override
```

Return `m_impl.getSize()`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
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

Return `m_impl.insert(element, Nil())`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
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

1. Set `Nil nil = {}`.

1. Return `m_impl.remove(element, nil)`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set::Entry entries[capacity];
Set set(entries, capacity);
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

### 6.10. setStorage (Typed Data)

```c++
void setStorage(Entry* entries, FwSizeType capacity)
```

`entries` must point to a primitive array of at least `capacity`
elements of type `Entry`.
The type `Entry` is defined [in this section](ExternalSortedArraySet.md#Public-Types).

Call `m_impl.setStorage(entries, capacity)`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
Set set;
Set::Entry entries[capacity];
set.setStorage(entries, capacity);
```

### 6.11. setStorage (Untyped Data)

```c++
void setStorage(ByteArray data, FwSizeType capacity)
```

`data` must be aligned according to 
[`getByteArrayAlignment()`](#getByteArrayAlignment) and must
contain at least [`getByteArraySize(capacity)`](#getByteArraySize) bytes.

Call `m_impl.setStorage(data, capacity)`.

_Example:_
```c++
using Set = ExternalSortedArraySet<U32>;
constexpr FwSizeType capacity = 10;
constexpr U8 alignment = Set::getByteArrayAlignment();
constexpr FwSizeType byteArraySize = Set::getByteArraySize(capacity);
alignas(alignment) U8 bytes[byteArraySize];
Set set;
set.setStorage(ByteArray(&bytes[0], sizeof bytes), capacity);
```

## 7. Public Static Functions

<a name="getByteArrayAlignment"></a>
### 7.1. getByteArrayAlignment

```c++
static constexpr U8 getByteArrayAlignment()
```

Return `SortedArraySetOrMapImpl<T, Nil>::getByteArrayAlignment()`.

<a name="getByteArraySize"></a>
### 7.2. getByteArraySize

```c++
static constexpr FwSizeType getByteArraySize(FwSizeType capacity)
```

Return `SortedArraySetOrMapImpl<T, Nil>::getByteArraySize(capacity)`.
