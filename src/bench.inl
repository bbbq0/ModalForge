// Stone and leather are surface finishes, independent of object presets.
// E* compliance, RMS texture scale, Gaussian contact-time width and support loss.
struct BenchFinish {
    float friction,bounce,rolling;
    double compliance,microns,width,loss;
};
constexpr BenchFinish stoneTop{.29f,.97f,.00035f,(1-.24*.24)/65e9,.16,.000062,.85};
constexpr BenchFinish leatherTop{1.48f,.26f,.010f,(1-.42*.42)/160e6,15.,.000152,2.1};
static const BenchFinish* top(bool split,int other,B pos){
    return split && other==-1?(pos.x()<0?&stoneTop:&leatherTop):nullptr;
}
void BenchWorld::solveConstraints(btContactSolverInfo& info){
    if(split)for(int i=0;i<getDispatcher()->getNumManifolds();++i){
        auto m=getDispatcher()->getManifoldByIndexInternal(i);
        auto a=m->getBody0(),b=m->getBody1();
        bool onA=a->getUserIndex()==-1;
        if(!onA && b->getUserIndex()!=-1)continue;
        auto object=onA?b:a;
        for(int j=0;j<m->getNumContacts();++j){
            auto& cp=m->getContactPoint(j);
            auto& surface=*top(true,-1,onA?cp.getPositionWorldOnA():cp.getPositionWorldOnB());
            cp.m_combinedFriction=surface.friction*object->getFriction();
            cp.m_combinedRestitution=surface.bounce*object->getRestitution();
            cp.m_combinedRollingFriction=surface.rolling+surface.friction*object->getRollingFriction();
        }
    }
    btDiscreteDynamicsWorld::solveConstraints(info);
}
// Annular section stays open. Subdivide each arc to keep the sagitta
// under 0.03 mm at workshop scale without 192 separate Bullet bodies.
static void hoopGeometry(Body& b){
    float r=b.spec.size*.5f,h=b.spec.size*(.012f/.42f),margin=.00012f;
    for(int arc=0;arc<24;++arc){
        auto wedge=std::make_unique<btConvexHullShape>();
        for(int j=0;j<=8;++j){
            float a=float((arc*8+j)*2*pi/192);
            for(float z:{margin-h,h-margin})for(float u:{r-margin,r*(.148f/.210f)+margin})
                wedge->addPoint(B(u*std::cos(a),u*std::sin(a),z),false);
        }
        wedge->setMargin(margin);wedge->recalcLocalAabb();
        b.compound.addChildShape(btTransform::getIdentity(),wedge.get());
        b.parts.push_back(std::move(wedge));
    }
}
