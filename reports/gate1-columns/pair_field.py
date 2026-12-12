"""Generate isolated versions of the hot field arithmetic. No changed results drive a World."""
from pair_capture import replace, require


def address(text):
    begin=text.index("SdfQuery CollisionShape::evaluateField")
    end=text.index("SdfQuery CollisionShape::traceFirstExit")
    hot=text[begin:end]
    for c in "xyz":
        for old,new in [(f"static_cast<int>(std::floor(u.{c}))",f"hotFloor(u.{c})"),
                        (f"floorDiv8(cell.{c})",f"cell.{c}>>3")]:
            require(hot.count(old)==2,old)
            hot=hot.replace(old,new)
    return text[:begin]+"""// Called only after the original finite point and scaled coordinate
// bounds. C++20 integer right shift is floor division by eight.
static inline int hotFloor(double x) {
    const int i=static_cast<int>(x);
    return i-(x<static_cast<double>(i));
}
"""+hot+text[end:]


def central(text):
    anchor="""        central.x+=weight*(at(offset+1)-at(offset-1));
        central.y+=weight*(at(offset+12)-at(offset-12));
        central.z+=weight*(at(offset+144)-at(offset-144));"""
    text=replace(text,anchor,"")
    return replace(text, """    central*=0.25*h_/(2*field_spacing_);
    const double g2=lengthSquared(grad);
    const double c2=lengthSquared(central);""",
        """    const double g2=lengthSquared(grad);
    const bool boundary=std::abs(value)<=1e-12*h_ && g2<1e-24;
    if(boundary || (value<0 && g2>=1e-24)) {
        // The one-sided normal is used unless this is a reconstructed
        // sharp boundary. Elsewhere we need only classify ||central||^2.
        const auto axis=[&](int stride) {
            double sum=0;
            for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
                const double weight=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
                const int offset=local.x+x+12*(local.y+y+12*(local.z+z));
                const auto at=[&values](int i) {return static_cast<double>(values[static_cast<std::size_t>(i)]);};
                sum+=weight*(at(offset+stride)-at(offset-stride));
            }
            return sum*(0.25*h_/(2*field_spacing_));
        };
        central.y=axis(12);
        if(boundary || central.y*central.y<1e-24) {
            central.x=axis(1);
            if(boundary || central.x*central.x<1e-24)central.z=axis(144);
        }
    }
    const double c2=lengthSquared(central);""")


def patch(text):
    anchor="        for(const SurfacePatch& patch:source.shape->surfacePatches())"
    first,second=text.split(anchor)
    first="#include \"patch_field.hpp\"\n"+first+"""        const CollisionShape& grid=*target.shape;
        const fixed_work::PatchField field{grid.h_,grid.field_spacing_,grid.dimensions_,grid.table_dimensions_,
            grid.sdf_bricks_,grid.sdf_table_,boundedFieldArithmetic() && grid.h_>=0x1p-16 && grid.h_<=0x1p16 &&
            grid.dimensions_.x<=(1<<20) && grid.dimensions_.y<=(1<<20) && grid.dimensions_.z<=(1<<20)};
"""
    second=replace(second,"SdfQuery seed=scalar_query(best_point);","auto seed=field.scalar(best_point,stats,scalar_query);")
    require(second.count("const SdfQuery q=scalar_query(point);")==2,"both scalar sites")
    second=second.replace("const SdfQuery q=scalar_query(point);","const auto q=field.scalar(point,stats,scalar_query);")
    second=replace(second,"q.field_value<seed.field_value","q.value<seed.value")
    second=replace(second,"SdfQuery best=query(best_point);","auto best=field.slope(best_point,seed,stats,query);")
    second=replace(second,"q.field_value<=best.field_value","q.value<=best.field_value")
    second=replace(second,"best=query(point);","best=field.slope(point,q,stats,query);")
    return first+anchor+second
