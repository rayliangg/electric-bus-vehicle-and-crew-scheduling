// The subset of CPLEX Concert used by SetPartitioning*.cpp, on top of the HiGHS C API.
// solve() rebuilds the model each time; LPs are warm started from the previous basis.
#ifndef HIGHS_ILOCPLEX_SHIM_EVSP_H
#define HIGHS_ILOCPLEX_SHIM_EVSP_H

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

extern "C" {
#include "interfaces/highs_c_api.h"
}

static const double IloInfinity = std::numeric_limits<double>::infinity();
typedef bool IloBool;
static const IloBool IloTrue = true;
static const IloBool IloFalse = false;

class IloException {
public:
    explicit IloException(std::string message) : message_(std::move(message)) {}
    const char* getMessage() const { return message_.c_str(); }
private:
    std::string message_;
};

namespace ilo_shim {
struct RangeImpl;
struct EnvImpl;
struct VarImpl {
    double lb = 0.0, ub = IloInfinity, obj = 0.0, value = 0.0, reduced_cost = 0.0;
    bool integer = false, ended = false;
    int index = -1;
    HighsInt basis = -1;                               // basis status after the last LP solve
    std::vector<std::pair<std::shared_ptr<RangeImpl>, double>> column;
};
using VarPtr = std::shared_ptr<VarImpl>;
struct RangeImpl {
    double lb = -IloInfinity, ub = IloInfinity, dual = 0.0;
    bool ended = false;
    int index = -1;
    HighsInt basis = -1;
    std::weak_ptr<EnvImpl> env;
    std::vector<std::pair<VarPtr, double>> terms;
};
using RangePtr = std::shared_ptr<RangeImpl>;
struct ObjImpl { double constant = 0.0; };
struct EnvImpl {
    std::vector<VarPtr> vars;
    std::ostringstream null_stream;
};
struct ModelImpl {
    std::shared_ptr<EnvImpl> env;
    std::vector<RangePtr> ranges;
    std::shared_ptr<ObjImpl> objective;
};
}

class IloEnv {
public:
    IloEnv() : impl_(std::make_shared<ilo_shim::EnvImpl>()) {}
    std::ostream& getNullStream() const { return impl_->null_stream; }
    void end() { if (impl_) impl_->vars.clear(); }
    std::shared_ptr<ilo_shim::EnvImpl> impl_;
};

class IloRange;
class IloObjective;

class IloNumColumn {
public:
    IloNumColumn& operator+=(const IloNumColumn& other)
    {
        entries.insert(entries.end(), other.entries.begin(), other.entries.end());
        if (other.has_obj) { obj += other.obj; has_obj = true; }
        if (!env && other.env) env = other.env;
        return *this;
    }
    void end() { entries.clear(); }
    std::vector<std::pair<ilo_shim::RangePtr, double>> entries;
    double obj = 0.0;
    bool has_obj = false;
    std::shared_ptr<ilo_shim::EnvImpl> env;
};

class IloNumVar {
public:
    enum Type { Float, Int, Bool };
    IloNumVar() = default;
    IloNumVar(const IloEnv& env, double lb = 0.0, double ub = IloInfinity, Type type = Float, const char* = nullptr)
    {
        create(env.impl_, lb, ub, type);
    }
    IloNumVar(const IloNumColumn& column, double lb = 0.0, double ub = IloInfinity, Type type = Float,
            const char* = nullptr)
    {
        if (!column.env)
            throw IloException("column refers to no range that is in a model");
        create(column.env, lb, ub, type);
        impl_->column = column.entries;
        impl_->obj = column.obj;
    }
    void setBounds(double lb, double ub) { impl_->lb = lb; impl_->ub = ub; }
    void setUB(double ub) { impl_->ub = ub; }
    void setName(const char*) {}
    void end() { if (impl_) { impl_->ended = true; impl_->column.clear(); } }
    ilo_shim::VarPtr impl_;
private:
    void create(const std::shared_ptr<ilo_shim::EnvImpl>& env, double lb, double ub, Type type)
    {
        impl_ = std::make_shared<ilo_shim::VarImpl>();
        impl_->lb = (type==Bool) ? std::max(lb, 0.0) : lb;
        impl_->ub = (type==Bool) ? std::min(ub, 1.0) : ub;
        impl_->integer = (type!=Float);
        if (env) env->vars.push_back(impl_);
    }
};

template<class T>
class IloArray {
public:
    IloArray() = default;
    explicit IloArray(const IloEnv&, size_t size = 0) : data_(std::make_shared<std::vector<T>>(size)) {}
    T& operator[](size_t index) { return (*data_)[index]; }
    const T& operator[](size_t index) const { return (*data_)[index]; }
    int getSize() const { return data_ ? static_cast<int>(data_->size()) : 0; }
    void add(const T& item) { data_->push_back(item); }
    void clear() { if (data_) data_->clear(); }
    std::shared_ptr<std::vector<T>> data_;
};

class IloNumArray : public IloArray<double> {
public:
    IloNumArray() = default;
    explicit IloNumArray(const IloEnv& env, size_t size = 0) : IloArray<double>(env, size) {}
};

class IloNumVarArray : public IloArray<IloNumVar> {
public:
    IloNumVarArray() = default;
    explicit IloNumVarArray(const IloEnv& env) : IloArray<IloNumVar>(env, 0) {}
    IloNumVarArray(const IloEnv& env, size_t size, double lb, double ub, IloNumVar::Type type = IloNumVar::Float)
            : IloArray<IloNumVar>(env, 0)
    {
        for (size_t i = 0; i<size; ++i)
            data_->push_back(IloNumVar(env, lb, ub, type));
    }
};

class IloExpr {
public:
    IloExpr() = default;
    explicit IloExpr(const IloEnv&) {}
    explicit IloExpr(const IloNumVar& var) { terms.emplace_back(var.impl_, 1.0); }
    IloExpr& operator+=(const IloNumVar& var) { terms.emplace_back(var.impl_, 1.0); return *this; }
    IloExpr& operator-=(const IloNumVar& var) { terms.emplace_back(var.impl_, -1.0); return *this; }
    void end() { terms.clear(); constant = 0.0; }
    std::vector<std::pair<ilo_shim::VarPtr, double>> terms;
    double constant = 0.0;
};
inline IloExpr operator+(IloExpr a, const IloNumVar& b) { a += b; return a; }
inline IloExpr operator-(IloExpr a, const IloNumVar& b) { a -= b; return a; }
inline IloExpr operator-(const IloNumVar& a, const IloNumVar& b) { IloExpr e(a); e -= b; return e; }

class IloRange {
public:
    IloRange() = default;
    IloRange(const IloExpr& expr, double lb, double ub) : impl_(std::make_shared<ilo_shim::RangeImpl>())
    {
        impl_->terms = expr.terms;
        impl_->lb = lb-expr.constant;
        impl_->ub = ub-expr.constant;
    }
    void setBounds(double lb, double ub) { impl_->lb = lb; impl_->ub = ub; }
    void setUB(double ub) { impl_->ub = ub; }
    void setName(const char*) {}
    void end() { if (impl_) { impl_->ended = true; impl_->terms.clear(); } }
    IloNumColumn operator()(double coefficient) const
    {
        IloNumColumn column;
        column.entries.emplace_back(impl_, coefficient);
        column.env = impl_->env.lock();
        return column;
    }
    ilo_shim::RangePtr impl_;
};
inline IloRange operator==(const IloExpr& e, double rhs) { return IloRange(e, rhs, rhs); }
inline IloRange operator<=(const IloExpr& e, double rhs) { return IloRange(e, -IloInfinity, rhs); }
inline IloRange operator>=(const IloExpr& e, double rhs) { return IloRange(e, rhs, IloInfinity); }
inline IloRange operator==(const IloNumVar& v, double rhs) { return IloExpr(v)==rhs; }
inline IloRange operator>=(const IloNumVar& v, double rhs) { return IloExpr(v)>=rhs; }
inline IloRange operator<=(double lb, const IloExpr& e) { return IloRange(e, lb, IloInfinity); }
inline IloRange operator<=(IloRange range, double ub) { range.impl_->ub = ub; return range; }

class IloRangeArray : public IloArray<IloRange> {
public:
    IloRangeArray() = default;
    explicit IloRangeArray(const IloEnv& env, size_t size = 0) : IloArray<IloRange>(env, size) {}
    void endElements()
    {
        if (data_)
            for (auto& range : *data_)
                range.end();
    }
};

class IloObjective {
public:
    IloObjective() = default;
    explicit IloObjective(const IloExpr& expr) : impl_(std::make_shared<ilo_shim::ObjImpl>())
    {
        impl_->constant = expr.constant;
        for (const auto& term : expr.terms)
            term.first->obj = term.second;
    }
    void setConstant(double constant) { impl_->constant = constant; }
    void setLinearCoef(const IloNumVar& var, double coefficient) { var.impl_->obj = coefficient; }
    IloNumColumn operator()(double coefficient) const
    {
        IloNumColumn column;
        column.obj = coefficient;
        column.has_obj = true;
        return column;
    }
    std::shared_ptr<ilo_shim::ObjImpl> impl_;
};
inline IloObjective IloMinimize(const IloEnv&, const IloExpr& expr) { return IloObjective(expr); }

class IloConversion {
public:
    IloConversion(const IloEnv&, const IloNumVarArray& vars, IloNumVar::Type type) : vars(vars), type(type) {}
    IloNumVarArray vars;
    IloNumVar::Type type;
};

class IloModel {
public:
    IloModel() = default;
    explicit IloModel(const IloEnv& env, const char* = nullptr) : impl_(std::make_shared<ilo_shim::ModelImpl>())
    {
        impl_->env = env.impl_;
    }
    void add(const IloObjective& objective) { impl_->objective = objective.impl_; }
    void add(const IloRange& range)
    {
        range.impl_->env = impl_->env;
        impl_->ranges.push_back(range.impl_);
    }
    void add(const IloRangeArray& ranges)
    {
        for (int i = 0; i<ranges.getSize(); ++i)
            if (ranges[i].impl_)
                add(ranges[i]);
    }
    void add(const IloConversion& conversion)
    {
        for (int i = 0; i<conversion.vars.getSize(); ++i) {
            ilo_shim::VarImpl& var = *conversion.vars[i].impl_;
            var.integer = (conversion.type!=IloNumVar::Float);
            if (conversion.type==IloNumVar::Bool) {
                var.lb = std::max(var.lb, 0.0);
                var.ub = std::min(var.ub, 1.0);
            }
        }
    }
    void end() { impl_.reset(); }
    std::shared_ptr<ilo_shim::ModelImpl> impl_;
};

class IloCplex {
public:
    enum IntParam { Threads, RootAlg };
    enum NumParam { EpGap };
    enum Algorithm { Primal = 1 };
    enum BasisStatus { NotABasicStatus, Basic, AtLower, AtUpper, FreeOrSuperbasic };
    typedef IloArray<BasisStatus> BasisStatusArray;

    IloCplex() = default;
    explicit IloCplex(const IloModel& model) : state_(std::make_shared<State>()) { state_->model = model.impl_; }

    void setOut(std::ostream& stream) { state_->quiet = (&stream==&state_->model->env->null_stream); }
    void setParam(IntParam param, int value) { if (param==RootAlg) state_->primal = (value==Primal); }
    void setParam(NumParam param, double value) { if (param==EpGap) state_->gap = value; }
    void end() { state_.reset(); }

    IloBool solve()
    {
        using namespace ilo_shim;
        State& s = *state_;
        ModelImpl& model = *s.model;
        std::vector<RangePtr>& ranges = model.ranges;
        ranges.erase(std::remove_if(ranges.begin(), ranges.end(), [](const RangePtr& r) { return r->ended; }),
                ranges.end());
        for (size_t r = 0; r<ranges.size(); ++r)
            ranges[r]->index = static_cast<int>(r);
        std::vector<VarPtr>& vars = model.env->vars;
        vars.erase(std::remove_if(vars.begin(), vars.end(), [](const VarPtr& v) { return v->ended; }), vars.end());
        const HighsInt num_col = static_cast<HighsInt>(vars.size());
        const HighsInt num_row = static_cast<HighsInt>(ranges.size());
        for (HighsInt c = 0; c<num_col; ++c)
            vars[c]->index = static_cast<int>(c);

        // Gather the coefficients column by column (entries from columns and from range expressions)
        std::vector<std::vector<std::pair<HighsInt, double>>> columns(num_col);
        for (HighsInt c = 0; c<num_col; ++c)
            for (const auto& entry : vars[c]->column)
                if (!entry.first->ended && entry.first->index>=0 && entry.first->index<num_row
                        && ranges[entry.first->index]==entry.first)
                    columns[c].emplace_back(entry.first->index, entry.second);
        for (HighsInt r = 0; r<num_row; ++r)
            for (const auto& term : ranges[r]->terms)
                if (!term.first->ended && term.first->index>=0 && term.first->index<num_col
                        && vars[term.first->index]==term.first)
                    columns[term.first->index].emplace_back(r, term.second);

        std::vector<double> col_cost(num_col), col_lower(num_col), col_upper(num_col), row_lower(num_row),
                row_upper(num_row), value;
        std::vector<HighsInt> start(num_col+1, 0), index, integrality(num_col);
        bool is_mip = false;
        for (HighsInt c = 0; c<num_col; ++c) {
            std::vector<std::pair<HighsInt, double>>& column = columns[c];
            std::sort(column.begin(), column.end());
            start[c] = static_cast<HighsInt>(index.size());
            for (size_t k = 0; k<column.size(); ++k) {
                if (k>0 && column[k].first==column[k-1].first)
                    value.back() += column[k].second;
                else {
                    index.push_back(column[k].first);
                    value.push_back(column[k].second);
                }
            }
            col_cost[c] = vars[c]->obj;
            col_lower[c] = vars[c]->lb;
            col_upper[c] = vars[c]->ub;
            integrality[c] = vars[c]->integer ? kHighsVarTypeInteger : kHighsVarTypeContinuous;
            is_mip = is_mip || vars[c]->integer;
        }
        start[num_col] = static_cast<HighsInt>(index.size());
        for (HighsInt r = 0; r<num_row; ++r) {
            row_lower[r] = ranges[r]->lb;
            row_upper[r] = ranges[r]->ub;
        }

        if (s.highs) Highs_destroy(s.highs);
        s.highs = Highs_create();
        Highs_setBoolOptionValue(s.highs, "output_flag", s.quiet ? 0 : 1);
        Highs_setIntOptionValue(s.highs, "threads", 1);
        Highs_setStringOptionValue(s.highs, "parallel", "off");
        const double offset = model.objective ? model.objective->constant : 0.0;
        HighsInt status;
        if (is_mip) {
            Highs_setDoubleOptionValue(s.highs, "mip_rel_gap", s.gap);
            status = Highs_passMip(s.highs, num_col, num_row, static_cast<HighsInt>(index.size()),
                    kHighsMatrixFormatColwise, kHighsObjSenseMinimize, offset, col_cost.data(), col_lower.data(),
                    col_upper.data(), row_lower.data(), row_upper.data(), start.data(), index.data(), value.data(),
                    integrality.data());
        }
        else {
            Highs_setStringOptionValue(s.highs, "solver", "simplex");
            if (s.primal)
                Highs_setIntOptionValue(s.highs, "simplex_strategy", 4);  // primal simplex
            status = Highs_passLp(s.highs, num_col, num_row, static_cast<HighsInt>(index.size()),
                    kHighsMatrixFormatColwise, kHighsObjSenseMinimize, offset, col_cost.data(), col_lower.data(),
                    col_upper.data(), row_lower.data(), row_upper.data(), start.data(), index.data(), value.data());
        }
        if (status==kHighsStatusError)
            throw IloException("HiGHS rejected the model");

        if (!is_mip && s.has_basis) {
            // Warm start: old columns and rows keep their status, new columns are nonbasic, new rows basic
            std::vector<HighsInt> col_status(num_col), row_status(num_row);
            HighsInt num_basic = 0;
            for (HighsInt c = 0; c<num_col; ++c) {
                HighsInt b = vars[c]->basis;
                if (b<0)
                    b = (col_lower[c]>-IloInfinity) ? kHighsBasisStatusLower
                            : (col_upper[c]<IloInfinity ? kHighsBasisStatusUpper : kHighsBasisStatusZero);
                else if (b==kHighsBasisStatusLower && col_lower[c]==-IloInfinity)
                    b = (col_upper[c]<IloInfinity) ? kHighsBasisStatusUpper : kHighsBasisStatusZero;
                else if (b==kHighsBasisStatusUpper && col_upper[c]==IloInfinity)
                    b = (col_lower[c]>-IloInfinity) ? kHighsBasisStatusLower : kHighsBasisStatusZero;
                col_status[c] = b;
                num_basic += (b==kHighsBasisStatusBasic);
            }
            for (HighsInt r = 0; r<num_row; ++r) {
                HighsInt b = ranges[r]->basis;
                if (b<0)
                    b = kHighsBasisStatusBasic;
                else if (b==kHighsBasisStatusLower && row_lower[r]==-IloInfinity)
                    b = (row_upper[r]<IloInfinity) ? kHighsBasisStatusUpper : kHighsBasisStatusBasic;
                else if (b==kHighsBasisStatusUpper && row_upper[r]==IloInfinity)
                    b = (row_lower[r]>-IloInfinity) ? kHighsBasisStatusLower : kHighsBasisStatusBasic;
                row_status[r] = b;
                num_basic += (b==kHighsBasisStatusBasic);
            }
            if (num_basic==num_row)
                Highs_setBasis(s.highs, col_status.data(), row_status.data());
        }

        if (Highs_run(s.highs)==kHighsStatusError)
            return IloFalse;
        if (Highs_getModelStatus(s.highs)!=kHighsModelStatusOptimal)
            return IloFalse;

        std::vector<double> col_value(num_col), col_dual(num_col), row_value(num_row), row_dual(num_row);
        Highs_getSolution(s.highs, col_value.data(), col_dual.data(), row_value.data(), row_dual.data());
        for (HighsInt c = 0; c<num_col; ++c) {
            vars[c]->value = col_value[c];
            vars[c]->reduced_cost = is_mip ? 0.0 : col_dual[c];
        }
        for (HighsInt r = 0; r<num_row; ++r)
            ranges[r]->dual = is_mip ? 0.0 : row_dual[r];
        if (!is_mip) {
            std::vector<HighsInt> col_status(num_col), row_status(num_row);
            if (Highs_getBasis(s.highs, col_status.data(), row_status.data())!=kHighsStatusError) {
                for (HighsInt c = 0; c<num_col; ++c)
                    vars[c]->basis = col_status[c];
                for (HighsInt r = 0; r<num_row; ++r)
                    ranges[r]->basis = row_status[r];
                s.has_basis = true;
            }
        }
        s.objective = Highs_getObjectiveValue(s.highs);
        return IloTrue;
    }

    double getObjValue() const { return state_->objective; }
    double getValue(const IloNumVar& var) const { return var.impl_->ended ? 0.0 : var.impl_->value; }
    void getValues(IloNumArray& values, const IloNumVarArray& vars) const
    {
        fill(values, vars.getSize());
        for (int i = 0; i<vars.getSize(); ++i)
            values[i] = getValue(vars[i]);
    }
    void getReducedCosts(IloNumArray& values, const IloNumVarArray& vars) const
    {
        fill(values, vars.getSize());
        for (int i = 0; i<vars.getSize(); ++i)
            values[i] = vars[i].impl_->reduced_cost;
    }
    void getDuals(IloNumArray& values, const IloRangeArray& ranges) const
    {
        fill(values, ranges.getSize());
        for (int i = 0; i<ranges.getSize(); ++i)
            values[i] = (ranges[i].impl_ && !ranges[i].impl_->ended) ? ranges[i].impl_->dual : 0.0;
    }
    void getBasisStatuses(BasisStatusArray& statuses, const IloNumVarArray& vars) const
    {
        if (!statuses.data_)
            statuses.data_ = std::make_shared<std::vector<BasisStatus>>();
        statuses.data_->assign(vars.getSize(), NotABasicStatus);
        for (int i = 0; i<vars.getSize(); ++i) {
            const HighsInt b = vars[i].impl_->basis;
            statuses[i] = (b==kHighsBasisStatusBasic) ? Basic : (b==kHighsBasisStatusUpper ? AtUpper
                    : (b==kHighsBasisStatusLower ? AtLower : FreeOrSuperbasic));
        }
    }
    void exportModel(const char* filename) { if (state_->highs) Highs_writeModel(state_->highs, filename); }

private:
    static void fill(IloNumArray& values, int size)
    {
        if (!values.data_)
            values.data_ = std::make_shared<std::vector<double>>();
        values.data_->assign(size, 0.0);
    }
    struct State {
        std::shared_ptr<ilo_shim::ModelImpl> model;
        void* highs = nullptr;
        bool quiet = false, primal = false, has_basis = false;
        double gap = 1e-4, objective = 0.0;
        ~State() { if (highs) Highs_destroy(highs); }
    };
    std::shared_ptr<State> state_;
};

#endif  //HIGHS_ILOCPLEX_SHIM_EVSP_H
