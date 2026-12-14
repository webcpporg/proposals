# libbitcoinkernel API inventory

Source: [Bitcoin Core v32.1 public C header](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/kernel/bitcoinkernel.h).

Source commit: `f0de87f040621468b956f01f526a43a010310501`.

Header Git blob: `066f2d584a857c1760e7d9b6c25e9d97a1b7850a`.

Observed exported functions: **136**. The disposition table below records the actual use of each symbol. Create/copy/destroy operations become factories and RAII in the production facade.

The design's coverage table assigns each family to a facade. Optional APIs from later revisions are excluded from this baseline.

| Family | Count | Native entry points |
| --- | ---: | --- |
| `tx_validation_state` | 4 | `btck_tx_validation_state_create`, `btck_tx_validation_state_get_validation_mode`, `btck_tx_validation_state_get_tx_validation_result`, `btck_tx_validation_state_destroy` |
| `transaction_output` | 5 | `btck_transaction_output_create`, `btck_transaction_output_get_script_pubkey`, `btck_transaction_output_get_amount`, `btck_transaction_output_copy`, `btck_transaction_output_destroy` |
| `transaction_spent_outputs` | 4 | `btck_transaction_spent_outputs_copy`, `btck_transaction_spent_outputs_count`, `btck_transaction_spent_outputs_get_coin_at`, `btck_transaction_spent_outputs_destroy` |
| `transaction_input` | 6 | `btck_transaction_input_copy`, `btck_transaction_input_get_out_point`, `btck_transaction_input_get_sequence`, `btck_transaction_input_get_witness_stack`, `btck_transaction_input_get_script_sig`, `btck_transaction_input_destroy` |
| `transaction_out_point` | 4 | `btck_transaction_out_point_copy`, `btck_transaction_out_point_get_index`, `btck_transaction_out_point_get_txid`, `btck_transaction_out_point_destroy` |
| `transaction` | 11 | `btck_transaction_create`, `btck_transaction_copy`, `btck_transaction_to_bytes`, `btck_transaction_count_outputs`, `btck_transaction_get_output_at`, `btck_transaction_get_input_at`, `btck_transaction_count_inputs`, `btck_transaction_get_locktime`, `btck_transaction_get_txid`, `btck_transaction_check`, `btck_transaction_destroy` |
| `precomputed_transaction_data` | 3 | `btck_precomputed_transaction_data_create`, `btck_precomputed_transaction_data_copy`, `btck_precomputed_transaction_data_destroy` |
| `script_pubkey` | 5 | `btck_script_pubkey_create`, `btck_script_pubkey_copy`, `btck_script_pubkey_verify`, `btck_script_pubkey_to_bytes`, `btck_script_pubkey_destroy` |
| `logging` | 7 | `btck_logging_disable`, `btck_logging_set_options`, `btck_logging_set_level_category`, `btck_logging_enable_category`, `btck_logging_disable_category`, `btck_logging_connection_create`, `btck_logging_connection_destroy` |
| `chain_parameters` | 5 | `btck_chain_parameters_create`, `btck_chain_parameters_create_signet`, `btck_chain_parameters_copy`, `btck_chain_parameters_get_consensus_params`, `btck_chain_parameters_destroy` |
| `context_options` | 5 | `btck_context_options_create`, `btck_context_options_set_chainparams`, `btck_context_options_set_notifications`, `btck_context_options_set_validation_interface`, `btck_context_options_destroy` |
| `context` | 4 | `btck_context_create`, `btck_context_copy`, `btck_context_interrupt`, `btck_context_destroy` |
| `block_tree_entry` | 6 | `btck_block_tree_entry_get_previous`, `btck_block_tree_entry_get_block_header`, `btck_block_tree_entry_get_height`, `btck_block_tree_entry_get_block_hash`, `btck_block_tree_entry_equals`, `btck_block_tree_entry_get_ancestor` |
| `chainstate_manager_options` | 7 | `btck_chainstate_manager_options_create`, `btck_chainstate_manager_options_set_worker_threads_num`, `btck_chainstate_manager_options_set_database_cache_bytes`, `btck_chainstate_manager_options_set_wipe_dbs`, `btck_chainstate_manager_options_update_block_tree_db_in_memory`, `btck_chainstate_manager_options_update_chainstate_db_in_memory`, `btck_chainstate_manager_options_destroy` |
| `chainstate_manager` | 8 | `btck_chainstate_manager_create`, `btck_chainstate_manager_get_best_entry`, `btck_chainstate_manager_process_block_header`, `btck_chainstate_manager_import_blocks`, `btck_chainstate_manager_process_block`, `btck_chainstate_manager_get_active_chain`, `btck_chainstate_manager_get_block_tree_entry_by_hash`, `btck_chainstate_manager_destroy` |
| `block_validation_state` | 5 | `btck_block_validation_state_create`, `btck_block_validation_state_get_validation_mode`, `btck_block_validation_state_get_block_validation_result`, `btck_block_validation_state_copy`, `btck_block_validation_state_destroy` |
| `block_spent_outputs` | 5 | `btck_block_spent_outputs_read`, `btck_block_spent_outputs_copy`, `btck_block_spent_outputs_count`, `btck_block_spent_outputs_get_transaction_spent_outputs_at`, `btck_block_spent_outputs_destroy` |
| `block_hash` | 5 | `btck_block_hash_create`, `btck_block_hash_equals`, `btck_block_hash_copy`, `btck_block_hash_to_bytes`, `btck_block_hash_destroy` |
| `block_header` | 10 | `btck_block_header_create`, `btck_block_header_copy`, `btck_block_header_get_hash`, `btck_block_header_get_prev_hash`, `btck_block_header_get_timestamp`, `btck_block_header_get_bits`, `btck_block_header_get_version`, `btck_block_header_get_nonce`, `btck_block_header_to_bytes`, `btck_block_header_destroy` |
| `block` | 10 | `btck_block_read`, `btck_block_create`, `btck_block_copy`, `btck_block_check`, `btck_block_count_transactions`, `btck_block_get_transaction_at`, `btck_block_get_header`, `btck_block_get_hash`, `btck_block_to_bytes`, `btck_block_destroy` |
| `chain` | 3 | `btck_chain_get_height`, `btck_chain_get_by_height`, `btck_chain_contains` |
| `witness_stack` | 4 | `btck_witness_stack_count_items`, `btck_witness_stack_get_item_at`, `btck_witness_stack_copy`, `btck_witness_stack_destroy` |
| `txid` | 4 | `btck_txid_copy`, `btck_txid_equals`, `btck_txid_to_bytes`, `btck_txid_destroy` |
| `coin` | 5 | `btck_coin_copy`, `btck_coin_confirmation_height`, `btck_coin_is_coinbase`, `btck_coin_get_output`, `btck_coin_destroy` |
| `set_mock_time` | 1 | `btck_set_mock_time` |

## Facade completion gate

Before implementation is declared complete, every entry above must be assigned one of: wrapped public behavior, private ownership machinery, explicitly separate diagnostics/testing facility, or a documented exclusion with a reason. The initial genesis intends coverage of every baseline family. This gate does not require a one-to-one public spelling of native functions.

A newer upstream checkout requires a fresh inventory and capability review. A compile-time concept does not verify that a linked binary matches the header.



## Disposition by symbol

The source column identifies the header with the direct reference. A name in
source establishes a mapping. It does not establish runtime coverage of every
branch. Native copies of borrowed objects are unnecessary when the facade
copies the projected data, retains an existing owner or reparses for isolation.

| Symbol | Disposition | Source or reason |
|---|---|---|
| `btck_block_check` | Adapter operation | primitives.hpp |
| `btck_block_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_block_count_transactions` | Adapter operation | primitives.hpp |
| `btck_block_create` | Private ownership | primitives.hpp |
| `btck_block_destroy` | Private ownership | chain.hpp, primitives.hpp |
| `btck_block_get_hash` | Adapter operation | chain.hpp, primitives.hpp |
| `btck_block_get_header` | Adapter operation | primitives.hpp |
| `btck_block_get_transaction_at` | Adapter operation | primitives.hpp |
| `btck_block_hash_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_block_hash_create` | Private ownership | chain.hpp |
| `btck_block_hash_destroy` | Private ownership | chain.hpp, primitives.hpp |
| `btck_block_hash_equals` | Excluded | Typed byte equality or instance and hash identity |
| `btck_block_hash_to_bytes` | Adapter operation | primitives.hpp |
| `btck_block_header_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_block_header_create` | Private ownership | chain.hpp, primitives.hpp |
| `btck_block_header_destroy` | Private ownership | chain.hpp, primitives.hpp |
| `btck_block_header_get_bits` | Adapter operation | primitives.hpp |
| `btck_block_header_get_hash` | Adapter operation | chain.hpp, primitives.hpp |
| `btck_block_header_get_nonce` | Adapter operation | primitives.hpp |
| `btck_block_header_get_prev_hash` | Adapter operation | primitives.hpp |
| `btck_block_header_get_timestamp` | Adapter operation | primitives.hpp |
| `btck_block_header_get_version` | Adapter operation | primitives.hpp |
| `btck_block_header_to_bytes` | Adapter operation | chain.hpp, primitives.hpp |
| `btck_block_read` | Adapter operation | chain.hpp |
| `btck_block_spent_outputs_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_block_spent_outputs_count` | Adapter operation | chain.hpp |
| `btck_block_spent_outputs_destroy` | Private ownership | chain.hpp |
| `btck_block_spent_outputs_get_transaction_spent_outputs_at` | Adapter operation | chain.hpp |
| `btck_block_spent_outputs_read` | Adapter operation | chain.hpp |
| `btck_block_to_bytes` | Adapter operation | primitives.hpp |
| `btck_block_tree_entry_equals` | Excluded | Typed byte equality or instance and hash identity |
| `btck_block_tree_entry_get_ancestor` | Adapter operation | chain.hpp |
| `btck_block_tree_entry_get_block_hash` | Adapter operation | chain.hpp |
| `btck_block_tree_entry_get_block_header` | Adapter operation | chain.hpp |
| `btck_block_tree_entry_get_height` | Adapter operation | chain.hpp |
| `btck_block_tree_entry_get_previous` | Adapter operation | chain.hpp |
| `btck_block_validation_state_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_block_validation_state_create` | Private ownership | primitives.hpp |
| `btck_block_validation_state_destroy` | Private ownership | chain.hpp, primitives.hpp |
| `btck_block_validation_state_get_block_validation_result` | Adapter operation | chain.hpp, primitives.hpp |
| `btck_block_validation_state_get_validation_mode` | Adapter operation | chain.hpp, primitives.hpp |
| `btck_chain_contains` | Adapter operation | chain.hpp |
| `btck_chain_get_by_height` | Adapter operation | chain.hpp |
| `btck_chain_get_height` | Adapter operation | chain.hpp |
| `btck_chain_parameters_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_chain_parameters_create` | Private ownership | primitives.hpp |
| `btck_chain_parameters_create_signet` | Adapter operation | primitives.hpp |
| `btck_chain_parameters_destroy` | Private ownership | primitives.hpp |
| `btck_chain_parameters_get_consensus_params` | Adapter operation | primitives.hpp |
| `btck_chainstate_manager_create` | Private ownership | chain.hpp |
| `btck_chainstate_manager_destroy` | Private ownership | chain.hpp |
| `btck_chainstate_manager_get_active_chain` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_get_best_entry` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_get_block_tree_entry_by_hash` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_import_blocks` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_options_create` | Private ownership | chain.hpp |
| `btck_chainstate_manager_options_destroy` | Private ownership | chain.hpp |
| `btck_chainstate_manager_options_set_database_cache_bytes` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_options_set_wipe_dbs` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_options_set_worker_threads_num` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_options_update_block_tree_db_in_memory` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_options_update_chainstate_db_in_memory` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_process_block` | Adapter operation | chain.hpp |
| `btck_chainstate_manager_process_block_header` | Adapter operation | chain.hpp |
| `btck_coin_confirmation_height` | Adapter operation | chain.hpp |
| `btck_coin_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_coin_destroy` | Excluded | Only borrowed through a live owner, no independent native allocation |
| `btck_coin_get_output` | Adapter operation | chain.hpp |
| `btck_coin_is_coinbase` | Adapter operation | chain.hpp |
| `btck_context_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_context_create` | Private ownership | chain.hpp |
| `btck_context_destroy` | Private ownership | chain.hpp |
| `btck_context_interrupt` | Adapter operation | chain.hpp |
| `btck_context_options_create` | Private ownership | chain.hpp |
| `btck_context_options_destroy` | Private ownership | chain.hpp |
| `btck_context_options_set_chainparams` | Adapter operation | chain.hpp |
| `btck_context_options_set_notifications` | Adapter operation | chain.hpp |
| `btck_context_options_set_validation_interface` | Adapter operation | chain.hpp |
| `btck_logging_connection_create` | Diagnostics or testing | logging.hpp |
| `btck_logging_connection_destroy` | Diagnostics or testing | logging.hpp |
| `btck_logging_disable` | Diagnostics or testing | logging.hpp |
| `btck_logging_disable_category` | Diagnostics or testing | logging.hpp |
| `btck_logging_enable_category` | Diagnostics or testing | logging.hpp |
| `btck_logging_set_level_category` | Diagnostics or testing | logging.hpp |
| `btck_logging_set_options` | Diagnostics or testing | logging.hpp |
| `btck_precomputed_transaction_data_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_precomputed_transaction_data_create` | Private ownership | consensus.hpp |
| `btck_precomputed_transaction_data_destroy` | Private ownership | consensus.hpp |
| `btck_script_pubkey_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_script_pubkey_create` | Private ownership | consensus.hpp |
| `btck_script_pubkey_destroy` | Private ownership | consensus.hpp |
| `btck_script_pubkey_to_bytes` | Adapter operation | primitives.hpp |
| `btck_script_pubkey_verify` | Adapter operation | consensus.hpp |
| `btck_set_mock_time` | Diagnostics or testing | test_clock.hpp |
| `btck_transaction_check` | Adapter operation | primitives.hpp |
| `btck_transaction_copy` | Private ownership | primitives.hpp |
| `btck_transaction_count_inputs` | Adapter operation | primitives.hpp |
| `btck_transaction_count_outputs` | Adapter operation | primitives.hpp |
| `btck_transaction_create` | Private ownership | primitives.hpp |
| `btck_transaction_destroy` | Private ownership | primitives.hpp |
| `btck_transaction_get_input_at` | Adapter operation | primitives.hpp |
| `btck_transaction_get_locktime` | Adapter operation | primitives.hpp |
| `btck_transaction_get_output_at` | Adapter operation | primitives.hpp |
| `btck_transaction_get_txid` | Adapter operation | primitives.hpp |
| `btck_transaction_input_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_transaction_input_destroy` | Excluded | Only borrowed through a live owner, no independent native allocation |
| `btck_transaction_input_get_out_point` | Adapter operation | primitives.hpp |
| `btck_transaction_input_get_script_sig` | Adapter operation | primitives.hpp |
| `btck_transaction_input_get_sequence` | Adapter operation | primitives.hpp |
| `btck_transaction_input_get_witness_stack` | Adapter operation | primitives.hpp |
| `btck_transaction_out_point_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_transaction_out_point_destroy` | Excluded | Only borrowed through a live owner, no independent native allocation |
| `btck_transaction_out_point_get_index` | Adapter operation | primitives.hpp |
| `btck_transaction_out_point_get_txid` | Adapter operation | primitives.hpp |
| `btck_transaction_output_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_transaction_output_create` | Private ownership | consensus.hpp |
| `btck_transaction_output_destroy` | Private ownership | consensus.hpp |
| `btck_transaction_output_get_amount` | Adapter operation | consensus.hpp, primitives.hpp |
| `btck_transaction_output_get_script_pubkey` | Adapter operation | consensus.hpp, primitives.hpp |
| `btck_transaction_spent_outputs_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_transaction_spent_outputs_count` | Adapter operation | chain.hpp |
| `btck_transaction_spent_outputs_destroy` | Excluded | Only borrowed through a live owner, no independent native allocation |
| `btck_transaction_spent_outputs_get_coin_at` | Adapter operation | chain.hpp |
| `btck_transaction_to_bytes` | Adapter operation | primitives.hpp |
| `btck_tx_validation_state_create` | Private ownership | primitives.hpp |
| `btck_tx_validation_state_destroy` | Private ownership | primitives.hpp |
| `btck_tx_validation_state_get_tx_validation_result` | Adapter operation | primitives.hpp |
| `btck_tx_validation_state_get_validation_mode` | Adapter operation | primitives.hpp |
| `btck_txid_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_txid_destroy` | Excluded | Only borrowed through a live owner, no independent native allocation |
| `btck_txid_equals` | Excluded | Typed byte equality or instance and hash identity |
| `btck_txid_to_bytes` | Adapter operation | primitives.hpp |
| `btck_witness_stack_copy` | Excluded | Owner retention, detached fields or independent reimport replaces native copying |
| `btck_witness_stack_count_items` | Adapter operation | primitives.hpp |
| `btck_witness_stack_destroy` | Excluded | Only borrowed through a live owner, no independent native allocation |
| `btck_witness_stack_get_item_at` | Adapter operation | primitives.hpp |
