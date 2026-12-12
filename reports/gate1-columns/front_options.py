"""Small transformations shared between outside-query screens and review."""
from pair_capture import replace


def local_sort(text):
    text=replace(text,"        std::uint64_t dynamic_pairs=0;",
                 "        std::uint64_t dynamic_pairs=0;\n        std::vector<CachedContact> prior_rows;")
    text=replace(text,"            std::vector<CachedContact> previous;\n            const ContactKey lower",
                 "            auto& previous=prior_rows;\n            previous.clear();\n            const ContactKey lower")
    cut="            hydrate(manifold,a,b,previous,pair_key,unit,margin,substep,result,true);"
    first=text.index("        std::sort(result.begin(),result.end(),[](const Constraint&")
    last=text.index("        for(std::size_t i=1;i<result.size();++i)",first)
    order=text[first:last].replace("result.begin(),","result.begin()+static_cast<std::ptrdiff_t>(begin),")
    order="\n".join("    "+s for s in order.splitlines())
    text=text[:first]+text[last:]
    return replace(text,cut,"""            const auto begin=result.size();
"""+cut+"""
            // Pair keys arrive in sorted order. Reorder only the at most
            // eight rows created by this pair; duplicate check stays global.
"""+order)


def vector_set(text):
    text=replace(text,"            queried_pairs.insert(pair);","")
    text=replace(text,"        return result;\n    };\n",
               "        queried_pairs=std::move(pairs);\n        return result;\n    };\n")
    return text


def ranges(text):
    anchor="        const auto queryPair=[&](const Link& pair) {"
    text=replace(text,anchor,"""        using Old=decltype(solved_impulses.begin());
        std::vector<std::pair<Old,Old>> spans;
        spans.reserve(pairs.size());
        auto cursor_old=solved_impulses.begin();
        for(const auto& pair:pairs) {
            while(cursor_old!=solved_impulses.end()
                && Link{cursor_old->first.a,cursor_old->first.b}<pair)++cursor_old;
            const auto lower=cursor_old;
            while(cursor_old!=solved_impulses.end()
                && Link{cursor_old->first.a,cursor_old->first.b}==pair)++cursor_old;
            spans.emplace_back(lower,cursor_old);
        }
        const auto queryPair=[&](const Link& pair,std::size_t index) {""")
    start=text.index("            const ContactKey history_lower")
    end=text.index("                if(old->first.revision_a",start)
    # Preserve floor metadata in the complete front-end as well.
    floor="            unsigned floor_rows=0,floor_loaded=0;\n" if "unsigned floor_rows=" in text[start:end] else ""
    text=text[:start]+floor+"""            for(auto old=spans[index].first;old!=spans[index].second;++old) {
"""+text[end:]
    text=text.replace("queryPair(pair)","queryPair(pair,static_cast<std::size_t>(&pair-pairs.data()))")
    text=text.replace("queryPair(pairs[index])","queryPair(pairs[index],index)")
    start=text.index("            const ContactKey lower",text.index("            auto& previous=prior_rows;"))
    end=text.index("                previous.push_back({old->first",start)
    return text[:start]+"""            const auto& range=spans[static_cast<std::size_t>(&entry-staged.data())];
            for(auto old=range.first;old!=range.second;++old)
"""+text[end:]


def fixed_match(text):
    start=text.index("    struct Edge {")
    end=text.index("    CacheMatches matches;",start)
    edge=text[start:text.index("    std::vector<Edge> edges;",start)].replace("{}","")
    text=text[:start]+edge+"""    // Both counts were checked against eight above. Only occupied
    // slots are written or read. No heap storage on a cache lookup.
    std::array<Edge,64> edge_storage;
    std::size_t used=0;
"""+text[end:]
    text=replace(text,"            edges.push_back({i,j,old.key.feature!=c.feature_id,da+db,1-cosine,",
                 "            edge_storage[used++]={i,j,old.key.feature!=c.feature_id,da+db,1-cosine,")
    text=replace(text,"                std::sqrt(std::max(da,db)),old.key.feature,c.feature_id});",
                      "                std::sqrt(std::max(da,db)),old.key.feature,c.feature_id};")
    return replace(text,"    std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b) {",
                """    std::span<Edge> edges(edge_storage.data(),used);
    std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b) {""")


def options(text,mode):
    if mode in ("map","ordered"):return text
    text=local_sort(text)
    if mode in ("ranges","combined","view"):text=ranges(text)
    if mode in ("vector","fixed","combined","view"):text=vector_set(text)
    if mode=="view":text=view_work(text)
    return text


def general_match(source):
    source=replace(source,"CacheMatches matchContactCache(const ContactManifold& current,",
                   "template<class Previous>\nCacheMatches matchContactCache(const ContactManifold& current,")
    source=replace(source,"const std::vector<CachedContact>& previous,","const Previous& previous,")
    return replace(source,"    for(const auto& old:previous) {",
                   "    for(std::size_t i=0;i<previous.size();++i) {\n        const auto& old=previous[i];")


def view_work(text):
    text=replace(text,"                          const std::vector<CachedContact>& previous,",
                 "                          const auto& previous,")
    first=text.index("        using Old=decltype(solved_impulses.begin());")
    end=text.index("        const auto queryPair=",first)
    text=text[:first]+"""        const auto spans=fixed_sweeps::priorSpans(solved_impulses,pairs);
"""+text[end:]
    text=replace(text,"        std::vector<CachedContact> prior_rows;\n","")
    start=text.index("            auto& previous=prior_rows;")
    end=text.index("            const auto begin=result.size();",start)
    return text[:start]+"""            const auto& previous=spans[static_cast<std::size_t>(&entry-staged.data())];
"""+text[end:]
