#!/bin/bash
# ollama-bridge.sh
# Usage: ./ai_client --auto ./ollama-bridge.sh
MODEL="llama3" # You can change this to your preferred model

PROMPT=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        -p)
            PROMPT="$2"
            shift 2
            ;;
        -f)
            PROMPT=$(cat "$2")
            shift 2
            ;;
        *)
            shift
            ;;
    esac
done

# Call ollama API for clean output
# Using curl to avoid progress bars and extra noise
PROMPT_JSON=$(printf '%s' "$PROMPT" | jq -sRr @json)
curl -s -X POST http://localhost:11434/api/generate -d "{
  \"model\": \"$MODEL\",
  \"prompt\": $PROMPT_JSON,
  \"stream\": false
}" | jq -r .response
