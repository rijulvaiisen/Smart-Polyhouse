# Firebase prototype data contract

The original firmware periodically writes `/sensorData` and `/relayStatus` using HTTP REST. Its optional read of `/control` is disabled by default. The portfolio dashboard reads local snapshots only and never communicates with Firebase or a physical relay.

| Path | Fields | Notes |
|---|---|---|
| /sensorData | temperature, humidity, soilMoisture, tankPercent, lightDark | C, RH %, raw ADC, tank %, bool; null means unavailable |
| /relayStatus | fan, pump, light | Device-reported Boolean status |
| /control | fan, pump, light | Historical bench-only commands; remote control disabled in firmware |
| /waterUsage/YYYY-MM-DD | liters | Optional historical input; firmware does not generate flow-meter totals |
| /sensorData/soilPercent | percentage | Optional, calibrated moisture value; not produced by the original firmware |
| /tankCapacityLiters | liters | Optional tank size for dashboard estimates |

See `examples/synthetic-snapshot.json` for the demo shape. The bundled history and percentages are synthetic. No Firebase project IDs, Wi-Fi credentials, actual telemetry, private tokens or public database rule files are included. A production version requires authenticated device and dashboard identities, appropriate database rules, verified TLS and validated control semantics.
