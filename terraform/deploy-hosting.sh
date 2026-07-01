#!/bin/bash
set -euo pipefail

# Deploy Firebase Hosting + Database rules after terraform apply
# Usage: ./deploy-hosting.sh

cd "$(dirname "$0")/.."

PROJECT_ID=$(cd terraform && terraform output -raw project_id)

echo "==> Deploying to project: $PROJECT_ID"

cd web

# Generate firebase config from terraform outputs
FIREBASE_CONFIG=$(cd ../terraform && terraform output -json firebase_config)
AUTH_DEVICE_URL=$(cd ../terraform && terraform output -raw auth_device_url)

echo "==> Firebase config:"
echo "$FIREBASE_CONFIG" | jq .

echo ""
echo "==> authDevice URL: $AUTH_DEVICE_URL"
echo ""
echo "Update web/public/index.html with the config above, then run:"
echo "  cd web"
echo "  firebase use $PROJECT_ID"
echo "  firebase deploy --only hosting,database"
