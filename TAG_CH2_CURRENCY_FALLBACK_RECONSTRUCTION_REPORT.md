# Currency and Fallback Reconstruction Boundary

No currency formula or fallback qualification was changed by Gate 4. The
existing TAG_CH2 online node remains the authority for Admission, currency,
query cleanup and DP semantics. The Explorer policy bridge only transports the
selected source identity and verified status back to the existing gate.

`QUERY_CLEANUP_UNCONFIRMED`, stale identities and invalid endpoints remain
blocking states. Any future recoverable currency classification must be tested
against the existing D-Fix contracts before adoption.
