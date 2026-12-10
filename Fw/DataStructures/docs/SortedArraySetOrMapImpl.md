# SortedArraySetOrMapImpl

`SortedArraySetOrMapImpl` is a `final` class template
defined in [`Fw/DataStructures`](sdd.md).
It represents a sorted-array-based implementation of a set or map.
Internally it maintains an [`ExternalArray`](ExternalArray.md) for
storing the entries in the set or map.
The entries are stored in strictly ascending order of key or element,
so lookup is a binary search and iteration visits the entries in
ascending order.

The time complexity of the operations is as follows, where _n_ is the
size of the set or map:

|Operation|Time|
|---------|----|
|`find`|_O_(log _n_)|
|`insert` of a key or element that is present|_O_(log _n_)|
|`insert` of a key or element that is not present|_O_(_n_)|
|`remove`|_O_(_n_)|
|`clear`|_O_(1)|
|Iteration over all entries|_O_(_n_)|

The storage is one [`Entry`](#Public-Type-Aliases) per unit of capacity.

Inserting a new key or element copies every entry above it, so filling
a set or map of capacity _c_ in descending order takes _c_(_c_ + 3) / 2
entry copies. Filling it in ascending order takes 2 _c_ entry copies.
Each insert of a new key or element copies its arguments into a local
entry and stores that entry, in addition to the shift.

Removing a key or element copies every entry above it: removing the
least of _n_ takes _n_ - 1 entry copies, and removing the greatest takes
none. Emptying a set or map of capacity _c_ in ascending order takes
_c_(_c_ - 1) / 2 entry copies; in descending order it takes none.

Inserting or removing an entry shifts the entries above it.
Do not insert or remove entries while iterating: the iterator may then
visit an entry twice or skip an entry, and after a removal or a clear it
may be out of range, so that `getEntry` fails an assertion.

## 1. Template Parameters

`SortedArraySetOrMapImpl` has the following template parameters.

|Kind|Name|Purpose|
|----|----|-------|
|`typename`|`KE`|The type of a key in a map or the element of a set|
|`typename`|`VN`|The type of a value in a map or Nil for set|

`KE` must provide `operator==` and `operator<`, and `operator<` must be
a strict total order on the keys or elements that is consistent with
`operator==`.

**WARNING:** If `operator<` is not a strict total order (for example,
`KE` is a floating-point type and a key or element is NaN), then
entries can become unreachable by `find` and `remove`, and no assertion
fails. Do not use such values as keys or elements.
`Fw::Time` is another such type when times with different time bases
can be stored: it treats them as incomparable. An insert of an
existing key or element can then add a duplicate entry and consume capacity.
An [array-based implementation](ArraySetOrMapImpl.md) does not depend
on `operator<`, so there such a value cannot make other entries
unreachable; a value that is not equal to itself (NaN) is still never
found or removed there, and each insert of it adds a new entry.

<a name="Public-Types"></a>
## 2. Public Types

<a name="Public-Type-Aliases"></a>
### 2.1. Type Aliases

`SortedArraySetOrMapImpl` defines the following type aliases:

|Name|Definition|
|----|----------|
|`Entry`|Alias for [`SetOrMapImplEntry<KE, VN>`](SetOrMapImplEntry.md)|

### 2.2. ConstIterator

`ConstIterator` is a public inner class of `SortedArraySetOrMapImpl`.
It provides non-modifying iteration over the elements of a `SortedArraySetOrMapImpl`
instance.
It is derived from [`SetOrMapImplConstIterator<KE,
VN>`](SetOrMapImplConstIterator.md).

## 3. Private Member Variables

`SortedArraySetOrMapImpl` has the following private member variables.

|Name|Type|Purpose|Default Value|
|----|----|-------|-------------|
|`m_entries`|[`ExternalArray<Entry>`](ExternalArray.md)|The array for storing the set or map entries. The entries at indices in `[0, m_size)` are in strictly ascending order of key or element.|C++ default initialization|
|`m_size`|`FwSizeType`|The number of entries in the set or map|0|

```mermaid
classDiagram
    SortedArraySetOrMapImpl *-- ExternalArray
    ExternalArray *-- "1..*" Entry
```

## 4. Public Constructors and Destructors

### 4.1. Zero-Argument Constructor

```c++
SortedArraySetOrMapImpl()
```

Initialize each member variable with its default value.

### 4.2. Constructor Providing Typed Backing Storage

```c++
SortedArraySetOrMapImpl(Entry* entries, FwSizeType capacity)
```

Call `setStorage(entries, capacity)`.

### 4.3. Constructor Providing Untyped Backing Storage

```c++
SortedArraySetOrMapImpl(ByteArray data, FwSizeType capacity)
```

`data` must be aligned according to
[`getByteArrayAlignment()`](#getByteArrayAlignment) and must
contain at least [`getByteArraySize(capacity)`](#getByteArraySize) bytes.

Call `setStorage(data, capacity)`.

### 4.4. Copy Constructor

```c++
SortedArraySetOrMapImpl(const SortedArraySetOrMapImpl<KE, VN>& impl)
```

Set `*this = impl`.

### 4.5. Destructor

```c++
~SortedArraySetOrMapImpl()
```

Defined as `= default`.

## 5. Public Member Functions

### 5.1. operator=

```c++
SortedArraySetOrMapImpl<KE, VN>& operator=(const SortedArraySetOrMapImpl<KE, VN>& impl)
```

1. If `&impl != this`

    1. Set `m_entries = impl.m_entries`.

    1. Set `m_size = impl.m_size`.

1. Return `*this`.

**WARNING:** The copy shares the backing storage of the original and
has its own size. It is not a snapshot. After either object is modified,
do not use the other one: its entries have been shifted or overwritten, so
its size is stale, it can hold duplicate or missing entries, `find` and
`remove` can miss stored entries, and no assertion fails.
The copy does not own the storage. If the original was given untyped
(`ByteArray`) storage, it destroys the entries when it is destroyed or
given other storage; do not use the copy after that.

### 5.2. begin

```c++
ConstIterator begin() const
```

Return `ConstIterator(*this)`.

### 5.3. clear

```c++
void clear()
```

Set `m_size = 0`.

### 5.4. end

```c++
ConstIterator end() const
```

1. Set `it = begin()`.

1. Call `it.setToEnd()`.

1. Return `it`.

### 5.5. find

```c++
Success find(const KE& keyOrElement, VN& valueOrNil) const
```

1. Set `status = Success::FAILURE`.

1. Set `index = lowerBound(keyOrElement)`.

1. If `matchesAt(index, keyOrElement)`

    1. Set `valueOrNil = m_entries[index].getValue()`.

    1. Set `status = Success::SUCCESS`.

1. Return `status`.

### 5.6. getCapacity

```c++
FwSizeType getCapacity() const
```

Return `m_entries.getSize()`.

### 5.7. getSize

```c++
FwSizeType getSize() const
```

Return `m_size`.

### 5.8. insert

```c++
Success insert(const KE& keyOrElement, const VN& valueOrNil)
```

1. Set `status = Success::FAILURE`.

1. Set `index = lowerBound(keyOrElement)`.

1. If `matchesAt(index, keyOrElement)`

    1. Call `m_entries[index].setValueOrNil(valueOrNil)`.

    1. Set `status = Success::SUCCESS`.

1. Otherwise if `m_size < getCapacity()`

    1. Set `entry = Entry(keyOrElement, valueOrNil)`.
       The copy is made before the shift because `keyOrElement` and
       `valueOrNil` may refer to entries that the shift moves.

    1. For `i` in `(index, m_size]`, in descending order,
       set `m_entries[i] = m_entries[i - 1]`.

    1. Set `m_entries[index] = entry`.

    1. Increment `m_size`.

    1. Set `status = Success::SUCCESS`.

1. Return `status`.

### 5.9. remove

```c++
Success remove(const KE& keyOrElement, VN& valueOrNil)
```

1. Set `status = Success::FAILURE`.

1. Set `index = lowerBound(keyOrElement)`.

1. If `matchesAt(index, keyOrElement)`

    1. Set `valueOrNil = m_entries[index].getValue()`.

    1. For `i` in `[index, m_size - 1)`, in ascending order,
       set `m_entries[i] = m_entries[i + 1]`.

    1. Decrement `m_size`.

    1. Set `status = Success::SUCCESS`.

1. Return `status`.

### 5.10. setStorage (Typed Data)

```c++
void setStorage(Entry* entries, FwSizeType capacity)
```

1. Call `m_entries.setStorage(entries, capacity)`.

1. Call `clear()`.

### 5.11. setStorage (Untyped Data)

```c++
void setStorage(ByteArray data, FwSizeType capacity)
```

`data` must be aligned according to
[`getByteArrayAlignment()`](#getByteArrayAlignment) and must
contain at least [`getByteArraySize(capacity)`](#getByteArraySize) bytes.

1. Call `m_entries.setStorage(data, capacity)`.

1. Call `clear()`.

## 6. Public Static Functions

<a name="getByteArrayAlignment"></a>
### 6.1. getByteArrayAlignment

```c++
static constexpr U8 getByteArrayAlignment()
```

Return `ExternalArray<Entry>::getByteArrayAlignment()`.

<a name="getByteArraySize"></a>
### 6.2. getByteArraySize

```c++
static constexpr FwSizeType getByteArraySize(FwSizeType capacity)
```

Return `ExternalArray<Entry>::getByteArraySize(capacity)`.

## 7. Private Helper Functions

### 7.1. lowerBound

```c++
FwSizeType lowerBound(const KE& keyOrElement) const
```

Return the least index `i` in `[0, m_size]` such that no entry at an
index in `[i, m_size)` has a key or element less than `keyOrElement`.

1. Set `low = 0` and `high = m_size`.

1. For `i` in `[0, m_size)`, while `low < high`

    1. Set `mid = low + (high - low) / 2`.

    1. If `m_entries[mid].getKey() < keyOrElement` then set `low = mid + 1`.

    1. Otherwise set `high = mid`.

1. Assert that `low == high`.

1. Return `low`.

Each iteration at least halves `high - low`, so the loop exits with
`low == high` after at most _floor_(log<sub>2</sub> `m_size`) + 1
iterations when `m_size > 0`, and after zero iterations when
`m_size == 0`. The bound of `m_size` iterations makes the loop a counted loop.

### 7.2. matchesAt

```c++
bool matchesAt(FwSizeType index, const KE& keyOrElement) const
```

Return `(index < m_size) && (m_entries[index].getKey() == keyOrElement)`.
