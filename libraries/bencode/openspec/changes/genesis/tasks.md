This is the maintainer checklist. Uncommitted draft work stays unchecked.
[STATUS](reference/STATUS.md) distinguishes executed reference checks from
pending integration. [Plan](reference/plan.md) locates each step.

## 1. Establish the contract

- [ ] 1.1 Review the exact grammar and policy boundaries with maintainers. (plan: Task 1, Step 1)
- [ ] 1.2 Approve or revise D9 and its Codecs parity scenarios. (plan: Task 1, Step 2)
- [ ] 1.3 Bind every requirement to a Gherkin scenario and executable cases. (plan: Task 1, Step 3)

## 2. Prove the foundations

- [ ] 2.1 Run positive and negative type tests before adding behavior. (plan: Task 2, Step 1)
- [ ] 2.2 Exercise every partition, EOF and backpressure transition in the shared reader. (plan: Task 2, Step 2)
- [ ] 2.3 Verify budgets, diagnostics and fixed workspace failures. (plan: Task 2, Step 3)

## 3. Build the two consumers

- [ ] 3.1 Exercise owning values, sorted insertion and allocator failure before adopting storage. (plan: Task 3, Step 1)
- [ ] 3.2 Check the DOM builder against events, arbitrary input ranges and strict prefix framing. (plan: Task 3, Step 2)
- [ ] 3.3 Verify the index, exact subranges, borrowing and explicit materialization. (plan: Task 3, Step 3)

## 4. Emit and convert

- [ ] 4.1 Prove canonical output, size, resume, iterator and sink guarantees. (plan: Task 4, Step 1)
- [ ] 4.2 Verify each read, write and construction direction for STL and user types. (plan: Task 4, Step 2)
- [ ] 4.3 Check the optional Codecs bridge, dependency boundaries and independent headers. (plan: Task 4, Step 3)

## 5. Qualify release candidates

- [ ] 5.1 Run all 16 examples, protocol fixtures, differential and generative tests. (plan: Task 5, Step 1)
- [ ] 5.2 Exercise sanitizers, sustained fuzz campaigns and the measured allocation paths. (plan: Task 5, Step 2)
- [ ] 5.3 Run benchmarks on controlled hosts and attach latency, allocation and size evidence. (plan: Task 5, Step 3)
- [ ] 5.4 Build native, Emscripten, WASIp2 and WASIp3 lanes with both exception settings. (plan: Task 5, Step 4)

## 6. Integrate after acceptance

- [ ] 6.1 Obtain project review, ownership and an implementation repository. (plan: Task 6, Step 1)
- [ ] 6.2 Integrate the submodule, metadata, CI, guide and generated MrDocs pages. (plan: Task 6, Step 2)
- [ ] 6.3 Require both main branches and CI before recording implementation or archiving. (plan: Task 6, Step 3)
