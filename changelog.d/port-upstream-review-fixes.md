- **Two review fixes from the upstream pull requests, now on the fork too.**
  The MQTT bridge's lag test fills the sensing broadcast before it starts
  the forwarder, so it sees the lag on every Tokio runtime instead of
  relying on a single-threaded one (from ruvnet/RuView#2679), and the
  sensing-server image runs `apt-get clean` after its Debian security
  updates (from ruvnet/RuView#2689).
