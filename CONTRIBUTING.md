# Taking part

Thank you for looking at Bluesglow. It is a hobby project, so an answer can take a while.

## Before you start

For anything larger than a small fix, open an [issue](https://github.com/timv2903/bluesglow/issues) first, so that nobody works for nothing. Two things guide every decision:

- **As close to the original as possible.** An amp or a pedal is its circuit. A value needs a source: a drawing, a data sheet, a measurement. If there is none, the documentation says that it is assumed
- **Easy to use.** A new knob has to be worth its place

## What must not go into the repository

- Recordings, captures (such as NAM files) and impulse responses, also as attachments of issues, unless they are your own work
- Scans of schematics, photographs and logos of manufacturers. A link is enough
- Code, unless you wrote it yourself or its licence is compatible with the [ISC licence](LICENSE). Say where it comes from, and add its notice to [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt)
- Names of brands, musicians or songs as names of amps, pedals and presets

## How to send a change

1. [Build it](docs/building.md) and run the [tests](docs/testing.md): `ctest --test-dir build --output-on-failure`
2. A change that is not meant to change the sound leaves `tests/fingerprint.txt` as it is. If the sound is meant to change, say so, and why
3. Open a pull request with a few words about what it does and how you checked it

What you send in is published under the [ISC licence](LICENSE), like the rest of Bluesglow.
