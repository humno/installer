if [ ! -f /var/tmp/allow-success ]; then
    echo "flaky: failing on purpose"
    exit 3
fi
echo "stage=$HUMNO_STAGE key=$(cat "$HUMNO_PERSONAL/tailscale.key")" > /var/tmp/flaky-succeeded
grep -q '"boot-test"' "$HUMNO_SETUP"
