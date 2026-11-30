echo "data: $HUMNO_DATA"
echo "personal: $HUMNO_PERSONAL"
grep -q '"environment"' "$HUMNO_SETUP" && echo "setup file holds the resolved setup"
cat "$HUMNO_PERSONAL/tailscale.key"
