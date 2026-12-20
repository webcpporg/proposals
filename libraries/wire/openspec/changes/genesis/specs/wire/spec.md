## ADDED Requirements

### Requirement: W01 Format independence

The Wire core SHALL NOT include any header of a concrete format, a document model, Boost.JSON,
a transport, a file system or a browser runtime. A program using one format SHALL build with the
other formats absent.

#### Scenario: W01 Core builds alone

- **GIVEN** a superproject containing only Config and Wire
- **WHEN** every Wire header is compiled alone
- **THEN** each compiles and none includes a format header

### Requirement: W02 Name resolution

The key of a described member SHALL be the format override when it is not a null view, else
`webcpp::wire::field_name<&T::member>` when it is not a null view, else the described identifier.
An explicit empty name and embedded zeroes SHALL keep their meaning. Two members resolving to the
same key SHALL make the record ineligible.

#### Scenario: W02 Renamed member

- **GIVEN** `file_entry{name, size}` with `wire::field_name<&file_entry::size>` equal to "length"
- **WHEN** a format without its own override resolves the keys
- **THEN** the keys are "name" and "length"

### Requirement: W03 Precomputed orders

A record schema SHALL provide, without run-time sorting, the declaration, bytewise and
length-first permutations of its keys. A writer SHALL select one at run time.

#### Scenario: W03 Two orders of one record

- **GIVEN** the renamed `file_entry`
- **WHEN** Bencode and deterministic CBOR write `file_entry{"demo", 42}`
- **THEN** Bencode writes `d6:lengthi42e4:name4:demoe` and CBOR writes
  `a2 64 6e 61 6d 65 64 64 65 6d 6f 66 6c 65 6e 67 74 68 18 2a`

### Requirement: W04 Checked destinations

The default reader SHALL clear a root sequence or map once, commit complete elements and
entries and assign a staged record or scalar only after completion. A reader explicitly
configured for reuse SHALL update the caller's storage and retain the allocator. On success
it SHALL remove stale elements. On failure it MAY leave partial updates in a valid object.
Either policy SHALL report refused insertions.

#### Scenario: W04 Refused insertion

- **GIVEN** a unique index that already holds an equivalent key
- **WHEN** an entry with that key completes
- **THEN** the operation fails with the binding's sink error and no success is reported

### Requirement: W05 One operation per output step

An output traversal SHALL submit exactly one writer operation per successful call, SHALL not
advance on a failed call, and SHALL supply the known size of each container.

#### Scenario: W05 Resumable traversal

- **GIVEN** a nested record with a sequence and a map
- **WHEN** a pull serializer reads it with one-byte buffers
- **THEN** the bytes equal the complete output

### Requirement: W06 Projection without reparsing

Projection SHALL only navigate the view, SHALL report descendant errors found lazily, and SHALL
reject missing, unknown and repeated record keys unless unknown keys are explicitly ignored.

#### Scenario: W06 Integer key is not text

- **GIVEN** a CBOR map whose first key is the integer 1
- **WHEN** it is projected into a record with text keys
- **THEN** projection fails with a type mismatch

### Requirement: W07 Cursor contract

A cursor SHALL be primed when constructed, SHALL keep `current()` valid until it advances, SHALL
borrow payload only from stable input, SHALL report exhaustion through `done()` and SHALL repeat
its first failure.

#### Scenario: W07 Sticky failure

- **GIVEN** a cursor over a truncated document
- **WHEN** the caller advances past the failure twice
- **THEN** both calls report the same error and `done()` is true

### Requirement: W08 Stop and resume

`drive` SHALL deliver each event once. When a visitor returns `flow::stop`, the event SHALL count
as consumed and a later call SHALL continue with the next event.

#### Scenario: W08 No redelivery

- **GIVEN** a visitor that stops after every third event
- **WHEN** the caller calls `drive` until it completes
- **THEN** the visitor saw every event exactly once in order

### Requirement: W09 Typed input from events

A typed reader SHALL fill a destination from events, accept string and key fragments at any split,
match record keys without allocating, and report missing, unknown, repeated keys and integer
overflow distinctly.

#### Scenario: W09 Every split

- **GIVEN** the manifest events with every text event split at each byte
- **WHEN** a typed reader consumes them
- **THEN** the destination equals the manifest each time

#### Scenario: W09 Consecutive roots

- **GIVEN** a cursor with two integers and a reader that completed the first
- **WHEN** the caller drives the completed reader again
- **THEN** it reports `invalid_state` and leaves the cursor on the second integer
- **AND** a new reader can consume the second integer

#### Scenario: W09 Interrupted construction

- **WHEN** construction of a temporary root or a mapped value raises an exception
- **THEN** the reader propagates the exception without publishing the incomplete object
- **AND** further delivery reports `invalid_state` without advancing the cursor

### Requirement: W10 Pull serializer

`reset(&source)` SHALL bind without writing. `read` SHALL write only produced bytes, report zero
capacity as insufficient buffer, return nothing after completion and keep the first failure until
reset.

#### Scenario: W10 Reuse

- **GIVEN** a serializer that completed one object
- **WHEN** it is reset with a different object
- **THEN** it writes the second object completely

#### Scenario: W10 Interrupted plan

- **GIVEN** a planner that modifies the encoder and then raises an exception
- **WHEN** the caller catches the exception and attempts another read
- **THEN** the read reports the binding's `invalid_state` without planning again or writing bytes
- **AND** resetting to a new source permits a fresh plan and complete output

### Requirement: W11 Loss-checked bridge

Forwarding an event SHALL write it only when the target writer declares the operation and can
represent the value; otherwise it SHALL fail with `unsupported_value` and write nothing.

#### Scenario: W11 Unrepresentable value

- **GIVEN** a writer without text
- **WHEN** a text event is forwarded
- **THEN** forwarding fails with `unsupported_value`

### Requirement: W12 Eligibility and record headers

A binding MAY reject a resolved name with `valid_name` or require sized output ranges
with `sized_ranges_only`. Both checks SHALL apply inside nested records. A format's
`source<T>` predicate SHALL constrain the serializer's reset. If the writer supports
`begin_record(count, keys)`, the traversal SHALL pass the resolved declaration-order
names with static lifetime and SHALL still visit fields in the selected order.

#### Scenario: W12 A renamed field

- **GIVEN** a member with its shared name overridden by the format
- **WHEN** a record writer requests names at record start
- **THEN** both the header and the field operation use the format's override

#### Scenario: W12 Recursive constraints

- **WHEN** a counted-only binding encounters an unsized sequence in a member
- **THEN** the containing source is ineligible before the serializer can bind it

### Requirement: W13 Stateful input and diagnostics

A binding MAY supply state per leaf and validate a fragmented record key. Wire SHALL
preserve lazy key errors from `record_key(key, ec)` even for an empty record. Event
offsets SHALL be unsigned 64-bit byte positions. A cursor's optional sticky error
SHALL cause the pump to fail before reporting exhaustion.

#### Scenario: W13 Priming failure

- **WHEN** a cursor is done at construction with a sticky parse error
- **THEN** the visitor is never called and the pump reports that error

#### Scenario: W13 Streaming input

- **WHEN** a text sequence or optimized binary block spans events
- **THEN** leaf state persists through the last fragment and no state leaks to the next value

### Requirement: W14 Faithful forwarding

A capable writer SHALL receive the container subtype and the fragments of a definite
string without assembling a temporary string. The bridge SHALL reject unsupported
fragments, inconsistent continuations and events marked non-preferred before emitting
the offending event. An event writer SHALL consume transient payloads before returning.
A writer that accepts only a count SHALL still receive that count.

#### Scenario: W14 Split string

- **WHEN** a three-byte character is split into three payload events of one byte each
- **THEN** the writer receives one header and all three bytes exactly once

#### Scenario: W14 Non-preferred head

- **WHEN** a source marks an encoding that would be silently shortened
- **THEN** the bridge reports unsupported_value without calling the writer

#### Scenario: W14 A reusable input slot

- **GIVEN** a producer that reuses one byte of storage after every callback
- **WHEN** the writer queues each payload for later delivery
- **THEN** delivery reproduces the bytes visible at each callback

### Requirement: W15 Capacity checks for grouped writes

`check_capacity` SHALL check a byte count against the remaining capacity of
a span or counting sink without allocating, changing the destination or
advancing its position. A refusal SHALL report the same error as a single
write of that size. The check SHALL leave other sinks and the supplied
error code unchanged. It SHALL NOT promise acceptance by an external sink.

#### Scenario: W15 Partially filled span

- **GIVEN** two accepted bytes in a five-byte span
- **WHEN** the caller checks a three-byte group followed by a four-byte group
- **THEN** the first fits and the second reports `insufficient_buffer`
- **AND** the bytes and position remain unchanged after both checks

#### Scenario: W15 Count overflow

- **GIVEN** a counting sink with one accepted byte
- **WHEN** the caller checks a group of `SIZE_MAX` bytes
- **THEN** the check reports `output_limit_exceeded` and the count remains one
