# Cross-Repository Revision and Fixture Recovery

The build is configured against Algorithm base `d0d55df0c5ae71758e7a3db6ee4ff3f1600c9f44`
and Explorer base `0c77ac7ba24744a38eb6f8fb56b6d575cdd3574f`. Adapter tests
receive the full Explorer SHA through `TAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION`.

The historical C4 fixture exists at
`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_<hash>/`.
The two tests incorrectly addressed the parent directory; they now resolve its
single hashed child and continue to validate the original manifest.
