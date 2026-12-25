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
assert out=="DEVOPSNX2_CLUSTER_V1\nN\tdemo\nP\tdemo\tweb\tRunning\t1\t1\nD\tdemo\tweb\t1\t2\nS\tdemo\tweb\tClusterIP\t1\n"
assert "PRIVATE_FIXTURE" not in out and "192.0.2.1" not in out
for bad in [{"kind":"List","items":[{"kind":"Secret","metadata":{"namespace":"demo","name":"x"}}]}, {"kind":"List","items":[{"kind":"Pod","metadata":{"namespace":"other","name":"x"}}]}, {"kind":"SecretList","items":[]}]:
    try: convert(bad,"demo")
    except ValueError: pass
    else: raise AssertionError("Rejected kind or namespace accepted")
print("Sanitized offline snapshot export checks passed")
