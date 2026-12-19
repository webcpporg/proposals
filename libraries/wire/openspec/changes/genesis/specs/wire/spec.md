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

Input SHALL clear a root sequence or map once, commit each complete element or entry, report a
refused insertion as an error and assign a record or scalar root only when it is complete.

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

### Requirement: W10 Pull serializer

`reset(&source)` SHALL bind without writing. `read` SHALL write only produced bytes, report zero
capacity as insufficient buffer, return nothing after completion and keep the first failure until
reset.

#### Scenario: W10 Reuse

- **GIVEN** a serializer that completed one object
- **WHEN** it is reset with a different object
- **THEN** it writes the second object completely

### Requirement: W11 Loss-checked bridge

Forwarding an event SHALL write it only when the target writer declares the operation and can
represent the value; otherwise it SHALL fail with `unsupported_value` and write nothing.

#### Scenario: W11 Unrepresentable value

- **GIVEN** a writer without text
- **WHEN** a text event is forwarded
- **THEN** forwarding fails with `unsupported_value`
