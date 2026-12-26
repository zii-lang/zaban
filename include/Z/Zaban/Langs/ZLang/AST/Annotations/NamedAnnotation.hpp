#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Annotations {
    /** @brief One segment of a type path, with its generic arguments. */
    template<typename OffsetType = std::size_t>
    struct TypeSegment {
        Atomic<OffsetType>                  name;
        std::vector<Annotation<OffsetType>> arguments;
    };

    /** @brief Represents a named type.
     *
     * Covers builtin names (`i32`), generic types (`vec<i32>`), types of
     * another module (`geom::Point`) and associated types
     * (`Iterator<Count>::Item`). Name resolution tells them apart.
     */
    template<typename OffsetType = std::size_t>
    class NamedAnnotationNode : public BaseAnnotationNode<OffsetType> {
       private:
        std::vector<TypeSegment<OffsetType>> m_segments;

       public:
        explicit NamedAnnotationNode(
            std::vector<TypeSegment<OffsetType>> segments) :
            m_segments(std::move(segments)) {
        }

        BaseAnnotationKind get_base_kind() const override {
            return BaseAnnotationKind::Named;
        }

        /** @brief Returns the path segments. Never empty. */
        const std::vector<TypeSegment<OffsetType>>& get_segments() const {
            return this->m_segments;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Annotations
