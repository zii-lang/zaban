#pragma once

#include <Z/Zaban/AST/Node.hpp>
#include <memory>

namespace Z::Zaban::AST {
    /** @brief Identifies the kind of declaration node in the Abstract Syntax
     * Tree.
     *
     * A DeclarationKind represents the category of a declaration introduced in
     * source code. Declarations introduce named entities into a scope, such as
     * types or variables.
     */
    enum class DeclarationKind {
        /** @brief A type declaration.
         *
         * Introduces a user-defined type into the program, such as a structure,
         * variant, enum, or other named type.
         *
         * Example:
         * @code
         * type i32 = "i32";
         * @endcode
         */
        TypeDecl,
        /** @brief A variable binding declaration.
         *
         * Introduces a named value binding.
         *
         * Example:
         * @code
         * let value: i32 = 10;
         * @endcode
         */
        LetDecl,
        /// Several declarators sharing one declaration's specifiers.
        GroupDecl,
        /// A trait: a named list of function signatures and associated types.
        TraitDecl,
        /// The implementation of a trait for one type.
        EnforceDecl,
        /// An import that binds a name from another module.
        UseDecl,
        /// A function listed in a signature file, without a body.
        SignatureDecl,
    };

    /** @brief Base interface for declaration AST nodes.
     *
     * DeclarationNode represents entities that introduce names into a scope,
     * such as type declarations and variable declarations.
     */
    template<typename OffsetType = std::size_t>
    class DeclarationNode : public Node<OffsetType> {
       private:
        bool m_is_public = false;

       public:
        /** @brief Virtual destructor for derived declaration nodes. */
        virtual ~DeclarationNode() = default;

        /** @brief Returns the declaration kind. */
        virtual DeclarationKind kind() const = 0;

        /** @brief Returns whether other modules can see this declaration. */
        bool is_public() const {
            return this->m_is_public;
        }

        void set_public(bool is_public) {
            this->m_is_public = is_public;
        }

        NodeKind node_kind() const override {
            return NodeKind::Declaration;
        }
    };

    /** @brief Shared reference to a declaration AST node.
     *
     * Declaration provides shared ownership semantics for Declaration nodes in
     * the AST.
     */
    template<typename OffsetType = std::size_t>
    using Declaration = std::shared_ptr<DeclarationNode<OffsetType>>;
}  // namespace Z::Zaban::AST
