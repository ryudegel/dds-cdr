#pragma once
#include "CdrBuffer.h"
#include "Xcdr1Codec.h"
namespace dds::cdr {
enum class Extensibility { FINAL, APPENDABLE, MUTABLE };
using BodyCodec=bool (*)(CdrBuffer&,void*);
// HANDLED_APPENDABLE opts into skipping a bounded XCDR1 APPENDABLE tail.
// XCDR2 accepts it only when the member was consumed exactly.
enum class MemberResult { HANDLED, UNKNOWN, ERROR, HANDLED_APPENDABLE };
enum class Xcdr1MemberTail { EXACT, APPENDABLE };
// Opt-in only; never negotiate from untrusted sample bytes. Legacy padding
// applies solely to known, fully decoded XCDR1 mutable structure members.
enum class Xcdr1MutableProfile { STRICT, OPENDDS_LEGACY_USER_TYPE, PADDED_LENGTH };

// Receive only, selected from trusted peer/schema configuration. The two
// legacy deviations are independent. Padded lengths accept only the exact
// 1..3 zero bytes needed to align a fully decoded known member to 4 bytes.
// APPENDABLE tail skipping is a separate schema-aware policy. Unknown MU
// members, malformed headers and nonzero legacy padding remain rejected.
// Strict defaults and every existing writer are unchanged.
struct Xcdr1CompatOptions {
    Xcdr1ParameterProfile header=Xcdr1ParameterProfile::STRICT;
    bool allow_padded_length=false;
};

struct MutableUnionReadOptions {
    Xcdr1MemberTail selected_tail=Xcdr1MemberTail::EXACT;
    // Only when the writer schema confirms the discriminator had no active branch.
    bool allow_missing_selected=false;
};
using MemberReader=MemberResult (*)(CdrBuffer&,uint32_t,void*);
using BranchSelector=bool (*)(CdrBuffer&,void*,BodyCodec&);
class AggregateCodec {
public:
    // Mutable bodies own member iteration, unknown-member policy and XCDR1 sentinel.
    static bool write(CdrBuffer&,Extensibility,BodyCodec,void*);
    static bool read(CdrBuffer&,Extensibility,BodyCodec,void*);
    // Direction-specific transactional union bodies; callbacks publish external state separately.
    static bool write_union_body(CdrBuffer&,BodyCodec,BodyCodec,void*);
    static bool read_union_body(CdrBuffer&,BodyCodec,BodyCodec,void*);
    static bool write_selected_union(CdrBuffer&,BranchSelector,void*);
    static bool read_selected_union(CdrBuffer&,BranchSelector,void*);
    // Legacy raw helpers require a caller-owned transaction.
    // Discriminator callback selects the active branch in context.
    static bool union_body(CdrBuffer&,BodyCodec discriminator,BodyCodec branch,void*);
    // XCDR2 plain/delimited optional presence, not mutable member omission.
    static bool write_mutable_member(CdrBuffer&,uint32_t id,bool mu,uint32_t length,BodyCodec,void*);
    // Explicit opt-in for schema-known fixed-size members; same length contract.
    // XCDR2 uses LC0..3 when possible; XCDR1 is unchanged.
    static bool write_mutable_member_compact(CdrBuffer&,uint32_t id,bool mu,uint32_t length,BodyCodec,void*);
    // Single-pass variable body: XCDR1 extended PID, XCDR2 LC4.
    // Body is called once; patch actual length after successful encoding.
    // XCDR1 always uses the extended header, even for small members.
    // Size parity: CdrSizeCalculator::sized_member_header(id), then body
    // with a member-local ScopedOrigin for XCDR1.
    static bool write_mutable_member_sized(CdrBuffer&,uint32_t id,bool mu,BodyCodec,void*);
    // XCDR2 only: schema-selected LC5/6/7, reusing the body's first
    // uint32 as NEXTINT. Verify exact encoded length before commit.
    static bool write_mutable_member_reused_length(CdrBuffer&,uint32_t id,bool mu,uint8_t lc,BodyCodec,void*);
    // Discriminator id is zero. Selector supplies the active branch id and codec.
    using UnionSelector=bool (*)(void*,uint32_t&,BodyCodec&);
    static bool write_mutable_union(CdrBuffer&,BodyCodec discriminator,uint32_t discriminator_length,UnionSelector,uint32_t branch_length,void*);
    // Explicit branch MU from the selected writer-side schema; legacy overload uses false.
    static bool write_mutable_union(CdrBuffer&,BodyCodec discriminator,uint32_t discriminator_length,UnionSelector,uint32_t branch_length,void*,bool branch_must_understand);
    // Single-pass variable selected branch; fixed discriminator length is
    // schema-known. XCDR2 discriminator uses compact header, branch uses sized
    // LC4 (XCDR1 extended PID). Existing union overloads are unchanged.
    static bool write_mutable_union_sized(CdrBuffer&,BodyCodec discriminator,uint32_t discriminator_length,UnionSelector,void*,bool branch_must_understand=false);
    static bool read_mutable_union(CdrBuffer&,BodyCodec discriminator,UnionSelector,void*);
    // On success, reports whether the selected reader branch was on the wire.
    static bool read_mutable_union(CdrBuffer&,BodyCodec discriminator,UnionSelector,void*,
                                   MutableUnionReadOptions,bool& branch_present);
    static bool read_mutable_union(CdrBuffer&,BodyCodec discriminator,UnionSelector,void*,
                                   MutableUnionReadOptions,bool& branch_present,Xcdr1CompatOptions);
    static bool read_mutable(CdrBuffer&,MemberReader,void*,const uint32_t* required=nullptr,size_t required_count=0);
    static bool read_mutable(CdrBuffer&,MemberReader,void*,const uint32_t*,size_t,Xcdr1MutableProfile);
    // Named entry avoids ambiguity with legacy enum overload and {} calls.
    static bool read_mutable_with_options(CdrBuffer&,MemberReader,void*,const uint32_t*,size_t,Xcdr1CompatOptions);
    static bool selected_union(CdrBuffer&,BranchSelector,void*);
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*);
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*,Xcdr1MemberTail);
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*,Xcdr1MemberTail,Xcdr1CompatOptions);
    static bool write_optional_xcdr1(CdrBuffer&,uint32_t id,bool present,uint32_t length,BodyCodec,void*);
    static bool write_optional_xcdr1(CdrBuffer&,uint32_t id,bool present,uint32_t length,BodyCodec,void*,bool must_understand);
    static bool write_optional(CdrBuffer&,bool present,BodyCodec,void*);
    static bool read_optional(CdrBuffer&,bool& present,BodyCodec,void*);
private:
    static bool write_mutable_member_impl(CdrBuffer&,uint32_t,bool,uint32_t,BodyCodec,void*,bool compact);
};
}
