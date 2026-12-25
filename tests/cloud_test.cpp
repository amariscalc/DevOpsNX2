#include "cloud_inventory.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace devops;
int main(int argc,char** argv){
    assert(argc==2);
    const auto p=CloudProvider::AWS;
    const std::string header="DEVOPSNX2_CLOUD_V1\tAWS\tDemo cloud\n";
    const std::string row="EC2\tdemo-api\teu-west-1\tRunning\n";
    CloudSnapshot s;std::string notice;
    assert(parse_cloud_inventory(header+row,p,"Demo cloud",s,notice)&&s.items.size()==1&&!s.demo);
    assert(!parse_cloud_inventory(header+row,CloudProvider::Azure,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+row,p,"Other",s,notice));
    assert(!parse_cloud_inventory(header+row+row,p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"IAM\tdemo\teu-west-1\tRunning\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"EC2\tdemo\teu-west-1\tRunning\textra\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"EC2\tdemo/secret\teu-west-1\tRunning\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"EC2\tdemo\teu-west-1\tOK\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(std::string(cloud_snapshot_limit+1,'x'),p,"Demo cloud",s,notice));
    assert(s.items.size()==1);
    std::string lots=header;for(size_t i=0;i<cloud_row_limit+1;++i)lots+="EC2\tdemo-"+std::to_string(i)+"\teu-west-1\tRunning\n";
    assert(!parse_cloud_inventory(lots,p,"Demo cloud",s,notice));
    {std::ofstream f(argv[1]);f<<header<<row;}
    assert(load_cloud_inventory(argv[1],p,"Demo cloud",s,notice));
    CloudBrowser b;b.replace(demo_cloud(CloudProvider::AWS));assert(b.snapshot().demo&&b.rows().size()==6);
    b.move_kind(1);assert(b.rows().size()==2);b.move(1);assert(b.selected()==1);b.move_kind(1);assert(b.rows().size()==1&&b.selected()==0);
    b.replace(demo_cloud(CloudProvider::Azure));assert(b.rows().size()==6&&b.snapshot().provider==CloudProvider::Azure);
    assert(parse_cloud_inventory(header,p,"Demo cloud",s,notice)&&s.items.empty());
    b.replace(s);b.move(1);assert(b.rows().empty()&&b.selected()==0);
    std::cout<<"Cloud inventory: profile binding, bounded imports, row validation and navigation passed\n";
}
