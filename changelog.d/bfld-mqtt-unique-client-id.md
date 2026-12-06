- **tests(bfld): prevent parallel MQTT `client_id` collisions in `mosquitto_integration`.**
  `unique_client_id` now appends a process-wide `AtomicU64` sequence counter
  so parallel tests cannot collide on the same timestamp, and `spawn_subscriber`
  logs eventloop errors before exiting.
