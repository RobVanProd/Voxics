// Differential check of projected derivative matrices, including artificial
// sparse graphs. Inputs need not be reachable by the application.
void matrices(unsigned count) {
    using namespace voxics;
    using namespace cb::detail;
    std::mt19937_64 rng(390633);
    auto unit=[&](){return double(int(rng()%20001)-10000)*.0001;};
    unsigned pass=0,rejected=0;
    for(unsigned seed=0;seed<count;++seed) {
        const unsigned n=1+rng()%cb::max_points,m=3*n;
        const unsigned nodes_n=2+rng()%std::min<unsigned>(cb::max_nodes-1,n);
        std::vector<cb::Node> nodes(nodes_n);
        for(unsigned i=1;i<nodes_n;++i)nodes[i].im=1.;
        std::vector<cb::Point> points(n);
        Matrix q{},jac{},fast{};
        std::array<Mat3,cb::max_points> d{};
        const double sigma=(seed%9==0?0:std::ldexp(1.,-int(rng()%43)));
        Vector b{},full{};
        for(unsigned i=0;i<n;++i) {
            auto& p=points[i];
            p.a=rng()%nodes_n;
            do p.b=rng()%nodes_n;while(p.b==p.a);
            auto& x=d[i];
            const unsigned kind=rng()%5;
            if(kind>=2) {
                x=Mat3::identity();
                if(kind>=4) {
                    x(1,0)=unit();x(2,0)=unit();x(1,1)=unit();x(2,2)=unit();x(1,2)=x(2,1)=unit();
                }
            }
            for(unsigned k=3*i;k<3*i+3;++k)
                b[k]=full[k]=seed%7?unit():std::copysign(0.,unit());
        }
        for(unsigned i=0;i<m;++i)for(unsigned j=0;j<m;++j) {
            const auto& a=points[i/3]; const auto& r=points[j/3];
            if((a.a && (a.a==r.a || a.a==r.b)) || (a.b && (a.b==r.a || a.b==r.b))) {
                if(seed%9==0)q[i][j]=double(i==j);
                else if(seed%9==1)q[i][j]=std::copysign(0.,unit());
                else if(seed%9==2)q[i][j]=std::copysign(1.,unit());
                else q[i][j]=unit()*std::ldexp(1.,seed%9==3?-900:seed%9==4?80:1);
            }
        }
        for(unsigned i=0;i<m;i+=3)for(unsigned k=0;k<3;++k)for(unsigned j=0;j<m;++j) {
            const auto& x=d[i/3];
            const auto v=x(k,0)*q[i][j]+x(k,1)*q[i+1][j]+x(k,2)*q[i+2][j];
            jac[i+k][j]=(i+k==j ? 1.+sigma:0.)-v;
        }
        const impact_front::Plan<cb::max_points> p(points,nodes,q,.7);
        demand(p.active,"unexpected dense policy");
        const bool a=linear(jac,full,m);
        const bool z=p.solve(fast,b,q,d.data(),sigma,m);
        demand(a==z,"different rejection decision");
        if(!a){++rejected;continue;}
        ++pass;
        for(unsigned j=0;j<m;++j) {
            demand(bits(full[j])==bits(b[j]),"different solve");
            for(unsigned k=j;k<m;++k)demand(bits(jac[j][k])==bits(fast[j][k]),"different upper factor");
        }
    }
    demand(pass && rejected,"missing singular case");
    std::cout<<"synthetic matrices: "<<pass<<" accepted "<<rejected<<" rejected\n";
}
