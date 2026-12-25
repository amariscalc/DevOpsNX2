import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from cluster_snapshot import convert
data={"kind":"List","items":[
    {"kind":"Pod","metadata":{"namespace":"demo","name":"web","annotations":{"ignored":"PRIVATE_FIXTURE"}},"spec":{"containers":[{"name":"web","env":[{"name":"DUMMY","value":"PRIVATE_FIXTURE"}]}]},"status":{"phase":"Running","containerStatuses":[{"name":"web","ready":True}]}},
    {"kind":"Deployment","metadata":{"namespace":"demo","name":"web"},"spec":{"replicas":2},"status":{"readyReplicas":1}},
    {"kind":"Service","metadata":{"namespace":"demo","name":"web"},"spec":{"type":"ClusterIP","clusterIP":"192.0.2.1","ports":[{"port":8080}]}}
]}
out=convert(data,"demo")
assert out=="DEVOPSNX2_CLUSTER_V2\nN\tdemo\nP\tdemo\tweb\tRunning\t1\t1\nD\tdemo\tweb\t1\t2\nS\tdemo\tweb\tClusterIP\t1\nA\tdemo\tD\tListed\nA\tdemo\tP\tListed\nA\tdemo\tS\tListed\n"
assert "PRIVATE_FIXTURE" not in out and "192.0.2.1" not in out
for bad in [{"kind":"List","items":[{"kind":"Secret","metadata":{"namespace":"demo","name":"x"},"data":{"ignored":"PRIVATE_FIXTURE"}}]}, {"kind":"List","items":[{"kind":"Pod","metadata":{"namespace":"other","name":"x"}}]}, {"kind":"UnsupportedList","items":[]}]:
    try: convert(bad,"demo")
    except ValueError: pass
    else: raise AssertionError("Rejected kind or namespace accepted")
new={"kind":"List","items":[
    {"kind":"Route","metadata":{"namespace":"demo","name":"web"},"spec":{"host":"web.demo.invalid","to":{"name":"web"},"tls":{"termination":"edge","key":"PRIVATE_FIXTURE"}},"status":{"ingress":[{"conditions":[{"type":"Admitted","status":"True"}]}]}},
    {"kind":"PersistentVolumeClaim","metadata":{"namespace":"demo","name":"data"},"spec":{"resources":{"requests":{"storage":"10Gi"}},"storageClassName":"demo-storage"},"status":{"phase":"Bound","capacity":{"storage":"10Gi"}}},
    {"kind":"ConfigMap","metadata":{"namespace":"demo","name":"config"},"immutable":True,"data":{"PRIVATE_FIXTURE":"PRIVATE_FIXTURE"}},
    {"kind":"Secret","metadata":{"namespace":"demo","name":"tls"},"type":"kubernetes.io/tls"}
]}
out=convert(new,"demo")
assert "R\tdemo\tweb\tAdmitted\tweb.demo.invalid\tweb\tedge" in out
assert "V\tdemo\tdata\tBound\t10Gi\t10Gi\tdemo-storage" in out
assert "C\tdemo\tconfig\tImmutable\t1" in out
assert "E\tdemo\ttls\tUnknown\tkubernetes.io/tls" in out and "PRIVATE_FIXTURE" not in out
assert "A\tdemo\tE\tListed" in convert({"kind":"SecretList","items":[]},"demo")
print("Sanitized offline snapshot export checks passed")
