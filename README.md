# Cbp

Lightweight C CLI client for the Gemini API using libcurl with minimal runtime dependencies.

## Build

    make

## Environment Variables

- GEMINI_API_KEY: Your Gemini API key (required).
- GEMINI_MODEL: Target Gemini model name (optional; defaults to gemini-1.5-flash).

## Usage

### 1. Direct prompt argument

    export GEMINI_API_KEY="your_api_key"
    export GEMINI_MODEL="gemini-2.5-flash"
    ./cbp "Explain why C is suitable for lightweight CLI tools."

### 2. Read prompt from file (-f)

    ./cbp -f prompt.txt

### 3. Read prompt from standard input (pipe / stdin)

    printf "Summarize this text in one sentence.\n" | ./cbp

## Exit Codes

- 0: Request succeeded and response text was extracted without API errors.
- 1: Invalid arguments, missing environment variable, empty/unreadable input, network/request failure, or Gemini API error response.

## CLI Usage

- `make` to build `cbp`
- `./cbp --help` for options
- `./cbp -f prompt.txt` to read from a file
- `printf "Summarize this\n" | ./cbp` for stdin

## CI & Testing

- `make ci && make clean` to run unit and CLI integration checks
