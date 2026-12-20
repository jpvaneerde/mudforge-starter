#!/bin/sh
# Deletes EVERY saved character, account and the data tied to their names, on the live server. Cannot be undone.
# Usage: tools/wipe_characters.sh --yes     (needs kubectl for the cluster that runs the game)
set -eu
[ "${1:-}" = "--yes" ] || { echo "This deletes all characters, accounts, mail, houses and market data. Run again with --yes."; exit 1; }
NS="${MUD_NAMESPACE:-mudforge}"
POD=$(kubectl -n "$NS" get pod -l app=mudforge -o jsonpath='{.items[0].metadata.name}')
ARGO_NS="${ARGO_NAMESPACE:-argocd}"
ARGO_APP="${ARGO_APP:-mudforge}"
echo "Stopping the game, wiping data in $POD ..."
# Argo CD would put the replica back at once, so its automatic sync is paused meanwhile
AUTO=$(kubectl -n "$ARGO_NS" get application "$ARGO_APP" -o jsonpath='{.spec.syncPolicy.automated}' 2>/dev/null || true)
if [ -n "$AUTO" ]; then
  kubectl -n "$ARGO_NS" patch application "$ARGO_APP" --type json -p '[{"op":"remove","path":"/spec/syncPolicy/automated"}]'
fi
kubectl -n "$NS" scale deploy/mudforge --replicas=0
kubectl -n "$NS" wait --for=delete "pod/$POD" --timeout=120s || true
# the data volume is mounted by a short-lived helper pod
kubectl -n "$NS" run wipe --rm -i --restart=Never --image=busybox --overrides='{"spec":{"containers":[{"name":"wipe","image":"busybox","command":["sh","-c","rm -rf /state/data/* && echo wiped"],"volumeMounts":[{"name":"state","mountPath":"/state"}]}],"volumes":[{"name":"state","persistentVolumeClaim":{"claimName":"mudforge"}}]}}'
# saves are also kept in Redis
for pattern in 'mud:save:*' 'mud:store:*'; do
  kubectl -n "$NS" exec deploy/mudforge-redis -- sh -c "redis-cli --scan --pattern '$pattern' | xargs -r -n 100 redis-cli del"
done
kubectl -n "$NS" scale deploy/mudforge --replicas=1
# automatic sync back on, as it was
if [ -n "$AUTO" ]; then
  kubectl -n "$ARGO_NS" patch application "$ARGO_APP" --type merge -p '{"spec":{"syncPolicy":{"automated":{"prune":true,"selfHeal":true}}}}'
fi
echo "Done. Log in, type newaccount, and make your account."
